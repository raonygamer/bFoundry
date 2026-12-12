#include <foundry/ui/FrontEndPageRegistry.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/FrontEndUpdate.hpp>
#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/scene/SceneManager.hpp>

#include <bjit/guest/Machine.hpp>
#include <bjit/guest/Memory.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstring>
#include <optional>
#include <utility>

namespace foundry::ui
{
    namespace
    {
        // aptLoadMovie's stack at its entry: the return address, then the movie's name.
        struct LoadMovieFrame
        {
            Padding<4> Unknown0;
            GPointer<const char> Movie;
        };

        static_assert(offsetof(LoadMovieFrame, Movie) == 4);

        // A widescreen TV's movie is named with this after the movie's name.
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
        // PageState once the page's movie has loaded, until its PagePrepare says it runs.
        constexpr std::uint32_t PageLoaded = 1;

        std::string_view view(const char* text) noexcept
        {
            return text ? std::string_view(text, strnlen(text, 64)) : std::string_view();
        }

        bool sameName(std::string_view left, std::string_view right) noexcept
        {
            return std::ranges::equal(left, right, [](char a, char b)
            {
                const auto lower = [](char c)
                {
                    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
                };
                return lower(a) == lower(b);
            });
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

        // What loading a page's movie left the game that the empty movie does not: the
        // numbers of the sounds its natives play, which the game keeps as each movie's sounds
        // load (FrontEnd::loadSound), by the game's own names for them.
        void giveSounds()
        {
            if (!black::FrontEnd::loadSound || !black::FrontEnd::soundNames)
            {
                return;
            }
            constexpr std::size_t ScrollName = 1;
            constexpr std::size_t MapName = 2;
            black::FrontEnd::loadSound(0, static_cast<std::uint32_t>(black::FrontEnd::Sound::Scroll), black::FrontEnd::soundNames[ScrollName]);
            black::FrontEnd::loadSound(0, static_cast<std::uint32_t>(black::FrontEnd::Sound::Map), black::FrontEnd::soundNames[MapName]);
        }
    }

    FrontEndPageRegistry::FrontEndPageRegistry(bjit::guest::Machine& recompiler, FrontEndUpdate& frontEnd, FrameEnd& frameEnd, scene::SceneManager& scenes, events::EventBus& events) :
        m_Scenes(scenes),
        m_Events(events),
        m_Hooks(recompiler)
    {
        if (!black::aptLoadMovie || !black::FrontEnd::emptyMovie)
        {
            Logger::warn("ui: front end pages disabled: aptLoadMovie not found");
            return;
        }
        // aptLoadMovie(movie): the level's path in EAX, as "_level4"; every load into a level
        // comes through it, the loader's (0x122330) and the empty movie the state change
        // loads into the loading screen's level once done (0x20D392).
        m_Hooks.hookInstruction(black::aptLoadMovie.address(), [this](bjit::hook::InstructionContext& context)
        {
            const std::optional<std::uint32_t> level = levelOf(view(bjit::guest::ToPointer<const char>(context.GetRegister(bjit::guest::Register::EAX))));
            if (!level || *level >= LevelCount)
            {
                return;
            }
            LoadMovieFrame& frame = *bjit::guest::ToPointer<LoadMovieFrame>(context.GetRegister(bjit::guest::Register::ESP));
            const GPointer<const char> loaded = frame.Movie;
            if (load(*level, movieOf(view(loaded.get())), loaded))
            {
                frame.Movie = GPointer<const char>(black::FrontEnd::emptyMovie.address());
            }
        });
        constexpr std::array Sites = { LeavingCheck };
        if (game::present(game::CodeSearch(recompiler), "front end pages playing out", Sites))
        {
            m_Hooks.hookInstruction(LeavingCheck.Address, [this](bjit::hook::InstructionContext& context)
            {
                leave(*bjit::guest::ToPointer<black::FrontEnd>(context.GetRegister(bjit::guest::Register::EBP)));
            });
        }
        frontEnd.add("front end pages", [this](black::FrontEnd& current)
        {
            update(current);
        });
        frameEnd.add("taking front end pages off", [this]
        {
            frameEnded();
        });
    }

    FrontEndPageRegistry::~FrontEndPageRegistry()
    {
        for (Level& level : m_Levels)
        {
            takeOff(level);
        }
        for (PageScene* scene : m_Leaving)
        {
            takeOff(scene);
        }
    }

    void FrontEndPageRegistry::replace(std::string movie, Factory factory)
    {
        const auto found = std::ranges::find_if(m_Entries, [&](const Entry& entry)
        {
            return sameName(entry.Movie, movie);
        });
        if (found != m_Entries.end())
        {
            found->Make = std::move(factory);
            return;
        }
        m_Entries.push_back({ .Movie = std::move(movie), .Make = std::move(factory) });
    }

    bool FrontEndPageRegistry::remove(std::string_view movie)
    {
        const auto found = std::ranges::find_if(m_Entries, [&](const Entry& entry)
        {
            return sameName(entry.Movie, movie);
        });
        if (found == m_Entries.end())
        {
            return false;
        }
        m_Entries.erase(found);
        for (Level& level : m_Levels)
        {
            if (sameName(level.Movie, movie))
            {
                takeOff(level);
            }
        }
        return true;
    }

    bool FrontEndPageRegistry::replaced(std::string_view movie) const noexcept
    {
        return find(movie) != nullptr;
    }

    PageScene* FrontEndPageRegistry::shown(std::uint32_t level) const noexcept
    {
        if (level >= LevelCount)
        {
            return nullptr;
        }
        PageScene* const scene = m_Levels[level].Shown;
        return alive(scene) ? scene : nullptr;
    }

    const FrontEndPageRegistry::Entry* FrontEndPageRegistry::find(std::string_view movie) const noexcept
    {
        const auto found = std::ranges::find_if(m_Entries, [&](const Entry& entry)
        {
            return sameName(entry.Movie, movie);
        });
        return found != m_Entries.end() && found->Make ? &*found : nullptr;
    }

    bool FrontEndPageRegistry::load(std::uint32_t index, std::string_view movie, GPointer<const char> loaded)
    {
        Level& level = m_Levels[index];
        // A movie loaded onto a level replaces the one there at once, as Apt does: only the
        // front end's leave lets a page play out.
        takeOff(level);
        level.Movie = movie;
        level.Prepared = false;
        const Entry* const entry = find(movie);
        if (!entry || m_Bypassed)
        {
            return false;
        }
        std::unique_ptr<PageScene> made = entry->Make(loaded);
        if (!made)
        {
            Logger::info("ui: page {}: no scene, movie shown", movie);
            return false;
        }
        PageSceneMade event(movie, *made);
        m_Events.publish(event);
        level.Shown = &static_cast<PageScene&>(m_Scenes.push(std::move(made)));
        giveSounds();
        Logger::info("ui: page {} level {}", movie, index);
        return true;
    }

    void FrontEndPageRegistry::update(black::FrontEnd& frontEnd)
    {
        Level& page = m_Levels[PageLevel];
        // The empty movie has no PagePrepare to say the page runs.
        if (alive(page.Shown) && !page.Prepared && frontEnd.PageState == PageLoaded && sameName(frontEnd.page(), page.Movie))
        {
            page.Prepared = true;
            page.Shown->prepare(frontEnd);
            frontEnd.PageState = black::FrontEnd::RunningPage;
        }
        for (const Level& level : m_Levels)
        {
            if (alive(level.Shown))
            {
                level.Shown->frontEndUpdate(frontEnd);
            }
        }
    }

    void FrontEndPageRegistry::leave(black::FrontEnd& frontEnd)
    {
        if (frontEnd.Leaving == Gone)
        {
            // The front end has let the page go, which for the empty movie in its place is at
            // once: its scene plays out first, as the movie's PageRelease did.
            takeOff(m_Levels[PageLevel], true);
        }
        else if (frontEnd.Leaving != black::FrontEnd::PlayingOut || !m_HoldingLeave)
        {
            return;
        }
        // The front end waits as for the movie's closing, until its last frame says it has
        // gone, which the scene's last says here.
        m_HoldingLeave = std::ranges::any_of(m_Leaving, [this](const PageScene* scene)
        {
            return alive(scene) && !scene->playedOut();
        });
        frontEnd.Leaving = m_HoldingLeave ? black::FrontEnd::PlayingOut : Gone;
    }

    void FrontEndPageRegistry::frameEnded()
    {
        const black::FrontEnd* const frontEnd = black::FrontEnd::get();
        const bool running = frontEnd && frontEnd->Ready;
        m_HoldingLeave = m_HoldingLeave && running;
        std::erase_if(m_Leaving, [&](PageScene* scene)
        {
            if (!alive(scene))
            {
                return true;
            }
            if (running && !scene->playedOut())
            {
                return false;
            }
            m_Scenes.remove(*scene);
            return true;
        });
        for (std::uint32_t index = 0; index < LevelCount; ++index)
        {
            Level& level = m_Levels[index];
            // A page goes with the front end; an overlay, as the loading screen, stays until
            // its level loads another movie, as it shows while the game's state changes.
            if (index == PageLevel && !running)
            {
                takeOff(level);
                level.Movie.clear();
            }
            else if (level.Shown && !alive(level.Shown))
            {
                // It closed itself; the level stays empty until the next movie.
                level.Shown = nullptr;
            }
        }
    }

    void FrontEndPageRegistry::takeOff(Level& level, bool letGo)
    {
        PageScene* const shown = std::exchange(level.Shown, nullptr);
        if (!alive(shown))
        {
            return;
        }
        if (letGo && shown->release())
        {
            m_Leaving.push_back(shown);
            return;
        }
        m_Scenes.remove(*shown);
    }

    void FrontEndPageRegistry::takeOff(PageScene* shown)
    {
        if (alive(shown))
        {
            m_Scenes.remove(*shown);
        }
    }

    bool FrontEndPageRegistry::alive(const PageScene* shown) const noexcept
    {
        return shown && m_Scenes.contains(shown);
    }
}
