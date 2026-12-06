#include <foundry/ui/PageScenes.hpp>

#include <foundry/Logger.hpp>
#include <foundry/apt/MovieData.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/FrontEndUpdate.hpp>
#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/scene/SceneManager.hpp>

#include <bjit/Memory.hpp>
#include <bjit/Recompiler.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <optional>
#include <utility>
#include <vector>

namespace foundry::ui
{
    namespace
    {
        constexpr std::string_view WideSuffix = "_wide";
        // The front end's levels, as it names them where it loads a movie into one
        // (FrontEnd + 0x38BF + level * 10).
        constexpr std::string_view LevelPrefix = "_level";

        // The front end's update (0x124330), with the front end in EBP, where it loads the
        // next page once the one shown has gone (Leaving 1), or else waits while its movie
        // plays out (2): mov eax, [ebp+0x388C]; cmp eax, 1; jne.
        constexpr game::CodeSite LeavingCheck = { 0x00124487, "8B 85 8C 38 00 00 83 F8 01 0F 85" };
        // Leaving once the page has gone.
        constexpr std::uint32_t Gone = 1;

        std::string_view view(const char* text) noexcept
        {
            return text ? std::string_view(text, strnlen(text, 64)) : std::string_view();
        }

        std::string_view movieOf(std::string_view loaded) noexcept
        {
            return loaded.ends_with(WideSuffix) ? loaded.substr(0, loaded.size() - WideSuffix.size()) : loaded;
        }

        std::optional<std::uint32_t> levelOf(std::string_view path) noexcept
        {
            if (!path.starts_with(LevelPrefix))
            {
                return std::nullopt;
            }
            path.remove_prefix(LevelPrefix.size());
            std::uint32_t level = 0;
            const auto [end, error] = std::from_chars(path.data(), path.data() + path.size(), level);
            return error == std::errc() && end == path.data() + path.size() ? std::optional(level) : std::nullopt;
        }
    }

    PageScenes::PageScenes(bjit::Recompiler& recompiler, FrontEndUpdate& frontEnd, FrameEnd& frameEnd, scene::SceneManager& scenes) :
        m_Scenes(scenes),
        m_Hooks(recompiler)
    {
        if (black::aptLoadMovie && black::FrontEnd::emptyMovie)
        {
            // aptLoadMovie(movie): the level's path in EAX, as "_level4"; every load into a
            // level comes through it, the loader's (0x122330) and the empty movie the state
            // change loads into the loading screen's level once done (0x20D392).
            m_Hooks.hookInstruction(black::aptLoadMovie.address(), [this](bjit::InstructionContext& context)
            {
                const std::optional<std::uint32_t> level = levelOf(view(bjit::toPointer<const char>(context.registerValue(bjit::Register::EAX))));
                if (!level || *level >= LevelCount)
                {
                    return;
                }
                auto* const argument = bjit::toPointer<std::uint32_t>(context.registerValue(bjit::Register::ESP) + 4);
                if (load(*level, movieOf(view(bjit::toPointer<const char>(*argument)))))
                {
                    *argument = black::FrontEnd::emptyMovie.address();
                }
            });
        }
        else
        {
            Logger::warn("ui: scenes in place of movies disabled: aptLoadMovie not found");
        }
        if (black::AptCallFunction)
        {
            // AptCallFunction(function, ...): the movie's path in EAX, as "_level4"; how the
            // game calls a page's script functions, as FmvHasFinished once its film is done.
            // The empty movie in a scene's place has none, so the scene takes the call.
            m_Hooks.hookInstruction(black::AptCallFunction.address(), [this](bjit::InstructionContext& context)
            {
                const std::optional<std::uint32_t> level = levelOf(view(bjit::toPointer<const char>(context.registerValue(bjit::Register::EAX))));
                if (!level || *level >= LevelCount)
                {
                    return;
                }
                scene::Scene* const shown = m_Levels[*level].Shown;
                auto* const page = shown && m_Scenes.contains(shown) ? dynamic_cast<PageScene*>(shown) : nullptr;
                if (page)
                {
                    const std::uint32_t function = *bjit::toPointer<std::uint32_t>(context.registerValue(bjit::Register::ESP) + 4);
                    page->called(view(bjit::toPointer<const char>(function)));
                }
            });
        }
        constexpr std::array sites = { LeavingCheck };
        if (game::present(game::CodeSearch(recompiler), "pages playing out", sites))
        {
            m_Hooks.hookInstruction(LeavingCheck.Address, [this](bjit::InstructionContext& context)
            {
                leave(*bjit::toPointer<fixes::layout::FrontEnd>(context.registerValue(bjit::Register::EBP)));
            });
        }
        frontEnd.add("scenes in place of pages", [this](fixes::layout::FrontEnd& current)
        {
            // The empty movie has no Prepare to say the page is ready.
            if (m_Levels[PageLevel].Shown && current.PageState == 1 && find(current.page()))
            {
                current.PageState = fixes::layout::FrontEnd::RunningPage;
            }
            for (const Level& level : m_Levels)
            {
                if (level.Shown && m_Scenes.contains(level.Shown))
                {
                    if (auto* const page = dynamic_cast<PageScene*>(level.Shown))
                    {
                        page->frontEndUpdate(current);
                    }
                }
            }
        });
        frameEnd.add("taking movies' scenes off", [this]
        {
            const fixes::layout::FrontEnd* const frontEnd = fixes::layout::FrontEnd::current();
            const bool running = frontEnd && frontEnd->Ready;
            std::erase_if(m_Leaving, [&](scene::Scene* scene)
            {
                if (!m_Scenes.contains(scene))
                {
                    return true;
                }
                if (running && !static_cast<const PageScene*>(scene)->playedOut())
                {
                    return false;
                }
                m_Scenes.remove(*scene);
                return true;
            });
            for (Level& level : m_Levels)
            {
                if (!frontEnd || !frontEnd->Ready)
                {
                    takeOff(level);
                    level.Movie.clear();
                }
                else if (level.Shown && !m_Scenes.contains(level.Shown))
                {
                    // It closed itself; the level stays empty until the next movie.
                    level.Shown = nullptr;
                }
            }
        });
    }

    PageScenes::~PageScenes()
    {
        for (Level& level : m_Levels)
        {
            takeOff(level);
        }
        for (scene::Scene* scene : m_Leaving)
        {
            takeOff(scene);
        }
    }

    void PageScenes::replace(std::string movie, Factory factory)
    {
        const auto found = std::ranges::find(m_Entries, movie, &Entry::Movie);
        if (found != m_Entries.end())
        {
            found->Make = std::move(factory);
            return;
        }
        m_Entries.push_back({ .Movie = std::move(movie), .Make = std::move(factory) });
    }

    bool PageScenes::remove(std::string_view movie)
    {
        const auto found = std::ranges::find_if(m_Entries, [&](const Entry& entry)
        {
            return apt::sameName(entry.Movie, movie);
        });
        if (found == m_Entries.end())
        {
            return false;
        }
        m_Entries.erase(found);
        for (Level& level : m_Levels)
        {
            if (apt::sameName(level.Movie, movie))
            {
                takeOff(level);
            }
        }
        return true;
    }

    bool PageScenes::replaced(std::string_view movie) const noexcept
    {
        return find(movie) != nullptr;
    }

    scene::Scene* PageScenes::shown(std::uint32_t level) const noexcept
    {
        if (level >= LevelCount)
        {
            return nullptr;
        }
        scene::Scene* const scene = m_Levels[level].Shown;
        return scene && m_Scenes.contains(scene) ? scene : nullptr;
    }

    const PageScenes::Entry* PageScenes::find(std::string_view movie) const noexcept
    {
        const auto found = std::ranges::find_if(m_Entries, [&](const Entry& entry)
        {
            return apt::sameName(entry.Movie, movie);
        });
        return found != m_Entries.end() && found->Make ? &*found : nullptr;
    }

    bool PageScenes::load(std::uint32_t index, std::string_view movie)
    {
        Level& level = m_Levels[index];
        takeOff(level, true);
        level.Movie = movie;
        const Entry* const entry = find(movie);
        if (!entry)
        {
            return false;
        }
        std::unique_ptr<scene::Scene> made = entry->Make();
        if (!made)
        {
            Logger::warn("ui: scene for {} not made, movie shown", movie);
            return false;
        }
        level.Shown = &m_Scenes.push(std::move(made));
        loadSounds(movie);
        Logger::info("ui: scene for {} level {}", movie, index);
        return true;
    }

    void PageScenes::loadSounds(std::string_view movie)
    {
        const std::optional<apt::MovieData> data = apt::MovieData::find(movie);
        if (!data || !black::FrontEnd::loadSound)
        {
            return;
        }
        // Apt loads the movies a movie imports from whole, and hands the game each sound,
        // by the name it is exported by, as each loads.
        std::vector<apt::MovieData> movies = { *data };
        for (const std::string_view imported : data->importedMovies())
        {
            if (std::optional<apt::MovieData> other = apt::MovieData::find(imported))
            {
                movies.push_back(*other);
            }
        }
        for (const apt::MovieData& from : movies)
        {
            for (const apt::Export& entry : from.exports())
            {
                const GPointer<const apt::CharacterHeader> character = from.character(entry.Character);
                if (entry.Name && character && character->Type == apt::CharacterType::Sound)
                {
                    black::FrontEnd::loadSound(0, GPointer<const apt::SoundCharacter>(character.address())->Number, entry.Name);
                }
            }
        }
    }

    void PageScenes::leave(fixes::layout::FrontEnd& frontEnd)
    {
        if (frontEnd.Leaving != Gone)
        {
            return;
        }
        // The front end has let the page go, which for the empty movie in its place is at
        // once: its scene plays out first, as the movie's Release and Update did (FERelease
        // 2, then 1 at Main's last frame), the front end waiting as for the movie.
        takeOff(m_Levels[PageLevel], true);
        const bool playing = std::ranges::any_of(m_Leaving, [this](scene::Scene* scene)
        {
            return m_Scenes.contains(scene) && !static_cast<const PageScene*>(scene)->playedOut();
        });
        if (playing)
        {
            frontEnd.Leaving = fixes::layout::FrontEnd::PlayingOut;
        }
    }

    void PageScenes::takeOff(Level& level, bool letGo)
    {
        scene::Scene* const shown = std::exchange(level.Shown, nullptr);
        if (!shown || !m_Scenes.contains(shown))
        {
            return;
        }
        auto* const page = dynamic_cast<PageScene*>(shown);
        if (letGo && page && page->release())
        {
            m_Leaving.push_back(shown);
            return;
        }
        m_Scenes.remove(*shown);
    }

    void PageScenes::takeOff(scene::Scene* shown)
    {
        if (shown && m_Scenes.contains(shown))
        {
            m_Scenes.remove(*shown);
        }
    }
}
