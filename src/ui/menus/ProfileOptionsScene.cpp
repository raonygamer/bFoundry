#include <foundry/ui/menus/ProfileOptionsScene.hpp>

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
        constexpr std::string_view MovieName = "profileoptions";
        constexpr std::string_view OnPoint = "Main.TextAnim.On_Text";
        constexpr std::string_view OffPoint = "Main.TextAnim.Off_Text";
        constexpr std::string_view AutosaveNative = "StartAutosaveSelect";
        constexpr std::string_view AutosaveOn = "FE_MemcardAutosaveOn";
        constexpr std::string_view MoveSound = "SNDValueChange";
        // gotoAndPlay(2) on a sound plays it.
        constexpr std::uint32_t SoundFrame = 1;
        // The films behind the page, as it sets them.
        constexpr std::int32_t Film = 2;
        constexpr std::int32_t LoopFilm = 1;

        using MenuInput = fixes::layout::MenuInput;
    }

    ProfileOptionsScene::ProfileOptionsScene(PageScripts& scripts) :
        MenuScene(scripts, std::string(MovieName))
    {
    }

    void ProfileOptionsScene::prepare()
    {
        Button& load = addButton("Main.TextAnim.Load_Text");
        Button& save = addButton("Main.TextAnim.Save_Text");
        Button& made = addButton("Main.TextAnim.New_Text");
        Button& autosave = addButton("Main.TextAnim.AutoSave_Text");
        m_Autosave = &autosave;
        setFocus(made);
        // New, load, save and autosave, going round.
        made.Up = &autosave;
        made.Down = &load;
        load.Up = &made;
        load.Down = &save;
        save.Up = &load;
        save.Down = &autosave;
        autosave.Up = &save;
        autosave.Down = &made;
        load.SelectFunction = [this]
        {
            scripts().call("StartLoadProfile");
        };
        save.SelectFunction = [this]
        {
            scripts().call("StartSaveProfile");
        };
        made.SelectFunction = [this]
        {
            scripts().call("StartNewProfile");
        };
        setPageBack(onXbox() ? "OptionsMenuXbox" : "OptionsMenu");
        scripts().setVariable("FECurrentFmv", Film);
        scripts().setVariable("FELoopFmv", LoopFilm);

        // Off where the game has it off, else on.
        const std::optional<PageScripts::Value> value = scripts().variable(AutosaveOn);
        const auto* const flag = value ? std::get_if<std::int32_t>(&*value) : nullptr;
        m_On = !(flag && *flag == 0);
        highlightClip(m_On ? OnPoint : OffPoint);
        clip().goTo(MoveSound, SoundFrame, true);
        scripts().call(AutosaveNative, { m_On ? "1" : "0" });
    }

    void ProfileOptionsScene::inputTaken(const fixes::layout::FrontEnd& frontEnd)
    {
        // The focus's ProcessInput: the autosave choice's, ProcessMapInput. On has Off to
        // its right, Off has On to its left.
        if (focus() != m_Autosave)
        {
            return;
        }
        if (frontEnd.Input == MenuInput::Right && m_On)
        {
            choose(false);
        }
        else if (frontEnd.Input == MenuInput::Left && !m_On)
        {
            choose(true);
        }
    }

    void ProfileOptionsScene::choose(bool on)
    {
        unhighlightClip(m_On ? OnPoint : OffPoint);
        m_On = on;
        highlightClip(m_On ? OnPoint : OffPoint);
        clip().goTo(MoveSound, SoundFrame, true);
        scripts().call(AutosaveNative, { m_On ? "1" : "0" });
    }
}
