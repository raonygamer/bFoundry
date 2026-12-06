#include <foundry/ui/menus/MissionModeSelectScene.hpp>

#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>

#include <string>
#include <variant>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie.
        constexpr std::string_view MovieName = "missionmodeselect";
        constexpr std::string_view Map = "Main.Map";
        constexpr std::string_view Info = "Main.PressXForInfo";
        constexpr std::string_view MoveNative = "LevelSelect";
        constexpr std::string_view MoveSound = "SNDValueChange";
        constexpr std::string_view UnlockedPrefix = "FELevelUnlocked";
        // A level's flag: open from 1, and 2 on the one last played.
        constexpr std::int32_t Open = 1;
        constexpr std::int32_t LastPlayed = 2;
        // The films behind the page, as it sets them.
        constexpr std::int32_t Film = 2;
        constexpr std::int32_t LoopFilm = 1;
        // gotoAndPlay(2) on a sound plays it.
        constexpr std::uint32_t SoundFrame = 1;

        using MenuInput = fixes::layout::MenuInput;

        // The map's frames, from 0, by level: where it rests on each page, and where it
        // starts travelling to it from a lower page and from a higher one; none where there
        // is none.
        struct Page
        {
            std::uint32_t Rest;
            std::optional<std::uint32_t> Forward;
            std::optional<std::uint32_t> Backward;
        };

        constexpr std::array<Page, MissionModeSelectScene::LevelCount> Pages = { {
            { 0, std::nullopt, 195 },
            { 14, 1, 180 },
            { 29, 15, 165 },
            { 44, 30, 150 },
            { 59, 45, 135 },
            { 74, 60, 120 },
            { 89, 75, 105 },
            { 104, 90, std::nullopt },
        } };
        // The frames the map stops on, each lighting the page's point: the pages' rests
        // going forward, and going back.
        constexpr std::array<std::uint32_t, 15> Stops = { 0, 14, 29, 44, 59, 74, 89, 104, 119, 134, 149, 164, 179, 194, 209 };

        std::string point(std::size_t level)
        {
            return std::string(Map) + ".Point" + std::to_string(level + 1);
        }
    }

    MissionModeSelectScene::MissionModeSelectScene(PageScripts& scripts) :
        MenuScene(scripts, std::string(MovieName))
    {
        // Each stop's script calls ChangePage, which the movie's scripts here do not run.
        for (const std::uint32_t stop : Stops)
        {
            clip().onFrame(std::string(Map), stop, [this]
            {
                clip().stop(Map);
                changePage();
            });
        }
    }

    void MissionModeSelectScene::prepare()
    {
        Button& info = addButton(std::string(Info));
        info.SelectPage = "Difficulty";
        setFocus(info);
        setPageBack("blacktitlemenu");
        scripts().setVariable("FECurrentFmv", Film);
        scripts().setVariable("FELoopFmv", LoopFilm);

        std::array<std::int32_t, LevelCount> flags{};
        for (std::size_t level = 0; level < LevelCount; ++level)
        {
            const std::optional<PageScripts::Value> value = scripts().variable(std::string(UnlockedPrefix) + std::to_string(level + 1));
            const auto* const flag = value ? std::get_if<std::int32_t>(&*value) : nullptr;
            flags[level] = flag ? *flag : 0;
            m_Points[level].Open = flags[level] >= Open;
        }
        // SetupLinks: Right to the next open level, Left to the last, not going round.
        for (std::size_t level = 0; level < LevelCount; ++level)
        {
            for (std::size_t other = 0; other < LevelCount; ++other)
            {
                if (!m_Points[other].Open)
                {
                    continue;
                }
                if (other < level)
                {
                    m_Points[level].Left = other;
                }
                else if (other > level && !m_Points[level].Right)
                {
                    m_Points[level].Right = other;
                }
            }
        }
        // The last played, past the first; else the first.
        std::size_t first = 0;
        for (std::size_t level = LevelCount - 1; level > 0; --level)
        {
            if (flags[level] == LastPlayed)
            {
                first = level;
                selectPage(level);
                break;
            }
        }
        focusPoint(first);
        changePage();
    }

    void MissionModeSelectScene::inputTaken(const fixes::layout::FrontEnd& frontEnd)
    {
        // ProcessMapInput.
        if (!m_Active || (frontEnd.Input != MenuInput::Left && frontEnd.Input != MenuInput::Right))
        {
            return;
        }
        const Point& active = m_Points[*m_Active];
        if (const std::optional<std::size_t> to = frontEnd.Input == MenuInput::Left ? active.Left : active.Right)
        {
            focusPoint(*to);
        }
    }

    void MissionModeSelectScene::selectPage(std::size_t level)
    {
        // Level 1's is always there.
        if (level > 0 && !m_Points[level].Open)
        {
            return;
        }
        // ClearPage.
        if (m_Page)
        {
            unhighlightClip(point(*m_Page));
        }
        const Page& page = Pages[level];
        if (m_Page && *m_Page < level && page.Forward)
        {
            clip().goTo(Map, *page.Forward, true);
        }
        else if (m_Page && *m_Page > level && page.Backward)
        {
            clip().goTo(Map, *page.Backward, true);
        }
        else
        {
            clip().goTo(Map, page.Rest, false);
        }
        m_Page = level;
    }

    void MissionModeSelectScene::changePage()
    {
        if (m_Page)
        {
            highlightClip(point(*m_Page));
        }
    }

    void MissionModeSelectScene::focusPoint(std::size_t level)
    {
        if (m_Active)
        {
            unhighlightClip(point(*m_Active));
        }
        m_Active = level;
        // The point's HighLightAction, in place of its highlight.
        selectPage(level);
        clip().goTo(MoveSound, SoundFrame, true);
        scripts().call(MoveNative, { std::to_string(level) });
    }
}
