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

        std::string_view View(const char* text) noexcept
        {
            return text ? std::string_view(text, strnlen(text, 64)) : std::string_view();
        }

        bool SameName(std::string_view left, std::string_view right) noexcept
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

        std::string_view MovieOf(std::string_view loaded) noexcept
        {
            return loaded.ends_with(WideSuffix) ? loaded.substr(0, loaded.size() - WideSuffix.size()) : loaded;
        }

        std::optional<std::uint32_t> LevelOf(std::string_view path) noexcept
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
        // load (FrontEnd::LoadSound), by the game's own names for them.
        void GiveSounds()
        {
            if (!black::FrontEnd::LoadSound || !black::FrontEnd::SoundNames)
            {
                return;
            }
            constexpr std::size_t ScrollName = 1;
            constexpr std::size_t MapName = 2;
            black::FrontEnd::LoadSound(0, static_cast<std::uint32_t>(black::FrontEnd::Sound::Scroll), black::FrontEnd::SoundNames[ScrollName]);
            black::FrontEnd::LoadSound(0, static_cast<std::uint32_t>(black::FrontEnd::Sound::Map), black::FrontEnd::SoundNames[MapName]);
        }
    }

    FrontEndPageRegistry::FrontEndPageRegistry(bjit::guest::Machine& machine, FrontEndUpdate& frontEnd, FrameEnd& frameEnd, scene::SceneManager& sceneManager, events::EventBus& eventBus) :
        scenes(sceneManager),
        events(eventBus),
        hooks(machine)
    {
        if (!black::aptLoadMovie || !black::FrontEnd::EmptyMovie)
        {
            Logger::Warn("ui: front end pages disabled: aptLoadMovie not found");
            return;
        }
        // aptLoadMovie(movie): the level's path in EAX, as "_level4"; every load into a level
        // comes through it, the loader's (0x122330) and the empty movie the state change
        // loads into the loading screen's level once done (0x20D392).
        hooks.HookInstruction(black::aptLoadMovie.GetAddress(), [this](bjit::hook::InstructionContext& context)
        {
            const std::optional<std::uint32_t> level = LevelOf(View(bjit::guest::ToPointer<const char>(context.GetRegister(bjit::guest::Register::EAX))));
            if (!level || *level >= LevelCount)
            {
                return;
            }
            LoadMovieFrame& frame = *bjit::guest::ToPointer<LoadMovieFrame>(context.GetRegister(bjit::guest::Register::ESP));
            const GPointer<const char> loaded = frame.Movie;
            if (Load(*level, MovieOf(View(loaded.Get())), loaded))
            {
                frame.Movie = GPointer<const char>(black::FrontEnd::EmptyMovie.GetAddress());
            }
        });
        constexpr std::array Sites = { LeavingCheck };
        if (game::Present(game::CodeSearch(machine), "front end pages playing out", Sites))
        {
            hooks.HookInstruction(LeavingCheck.Address, [this](bjit::hook::InstructionContext& context)
            {
                Leave(*bjit::guest::ToPointer<black::FrontEnd>(context.GetRegister(bjit::guest::Register::EBP)));
            });
        }
        frontEnd.Add("front end pages", [this](black::FrontEnd& current)
        {
            Update(current);
        });
        frameEnd.Add("taking front end pages off", [this]
        {
            FrameEnded();
        });
    }

    FrontEndPageRegistry::~FrontEndPageRegistry()
    {
        for (Level& level : levels)
        {
            TakeOff(level);
        }
        for (PageScene* scene : leaving)
        {
            TakeOff(scene);
        }
    }

    void FrontEndPageRegistry::Replace(std::string movie, Factory factory)
    {
        const auto found = std::ranges::find_if(entries, [&](const Entry& entry)
        {
            return SameName(entry.Movie, movie);
        });
        if (found != entries.end())
        {
            found->Make = std::move(factory);
            return;
        }
        entries.push_back({ .Movie = std::move(movie), .Make = std::move(factory) });
    }

    bool FrontEndPageRegistry::Remove(std::string_view movie)
    {
        const auto found = std::ranges::find_if(entries, [&](const Entry& entry)
        {
            return SameName(entry.Movie, movie);
        });
        if (found == entries.end())
        {
            return false;
        }
        entries.erase(found);
        for (Level& level : levels)
        {
            if (SameName(level.Movie, movie))
            {
                TakeOff(level);
            }
        }
        return true;
    }

    bool FrontEndPageRegistry::IsReplaced(std::string_view movie) const noexcept
    {
        return Find(movie) != nullptr;
    }

    PageScene* FrontEndPageRegistry::Shown(std::uint32_t level) const noexcept
    {
        if (level >= LevelCount)
        {
            return nullptr;
        }
        PageScene* const scene = levels[level].Shown;
        return IsAlive(scene) ? scene : nullptr;
    }

    const FrontEndPageRegistry::Entry* FrontEndPageRegistry::Find(std::string_view movie) const noexcept
    {
        const auto found = std::ranges::find_if(entries, [&](const Entry& entry)
        {
            return SameName(entry.Movie, movie);
        });
        return found != entries.end() && found->Make ? &*found : nullptr;
    }

    bool FrontEndPageRegistry::Load(std::uint32_t index, std::string_view movie, GPointer<const char> loaded)
    {
        Level& level = levels[index];
        // A movie loaded onto a level replaces the one there at once, as Apt does: only the
        // front end's leave lets a page play out.
        TakeOff(level);
        level.Movie = movie;
        level.Prepared = false;
        const Entry* const entry = Find(movie);
        if (!entry || bypassed)
        {
            return false;
        }
        std::unique_ptr<PageScene> made = entry->Make(loaded);
        if (!made)
        {
            Logger::Info("ui: page {}: no scene, movie shown", movie);
            return false;
        }
        PageSceneMade event(movie, *made);
        events.Publish(event);
        level.Shown = &static_cast<PageScene&>(scenes.Push(std::move(made)));
        GiveSounds();
        Logger::Info("ui: page {} level {}", movie, index);
        return true;
    }

    void FrontEndPageRegistry::Update(black::FrontEnd& frontEnd)
    {
        Level& page = levels[PageLevel];
        // The empty movie has no PagePrepare to say the page runs.
        if (IsAlive(page.Shown) && !page.Prepared && frontEnd.PageState == PageLoaded && SameName(frontEnd.GetPage(), page.Movie))
        {
            page.Prepared = true;
            page.Shown->Prepare(frontEnd);
            frontEnd.PageState = black::FrontEnd::RunningPage;
        }
        for (const Level& level : levels)
        {
            if (IsAlive(level.Shown))
            {
                level.Shown->FrontEndUpdate(frontEnd);
            }
        }
    }

    void FrontEndPageRegistry::Leave(black::FrontEnd& frontEnd)
    {
        if (frontEnd.Leaving == Gone)
        {
            // The front end has let the page go, which for the empty movie in its place is at
            // once: its scene plays out first, as the movie's PageRelease did.
            TakeOff(levels[PageLevel], true);
        }
        else if (frontEnd.Leaving != black::FrontEnd::PlayingOut || !holdingLeave)
        {
            return;
        }
        // The front end waits as for the movie's closing, until its last frame says it has
        // gone, which the scene's last says here.
        holdingLeave = std::ranges::any_of(leaving, [this](const PageScene* scene)
        {
            return IsAlive(scene) && !scene->IsPlayedOut();
        });
        frontEnd.Leaving = holdingLeave ? black::FrontEnd::PlayingOut : Gone;
    }

    void FrontEndPageRegistry::FrameEnded()
    {
        const black::FrontEnd* const frontEnd = black::FrontEnd::Get();
        const bool running = frontEnd && frontEnd->Ready;
        holdingLeave = holdingLeave && running;
        std::erase_if(leaving, [&](PageScene* scene)
        {
            if (!IsAlive(scene))
            {
                return true;
            }
            if (running && !scene->IsPlayedOut())
            {
                return false;
            }
            scenes.Remove(*scene);
            return true;
        });
        for (std::uint32_t index = 0; index < LevelCount; ++index)
        {
            Level& level = levels[index];
            // A page goes with the front end; an overlay, as the loading screen, stays until
            // its level loads another movie, as it shows while the game's state changes.
            if (index == PageLevel && !running)
            {
                TakeOff(level);
                level.Movie.clear();
            }
            else if (level.Shown && !IsAlive(level.Shown))
            {
                // It closed itself; the level stays empty until the next movie.
                level.Shown = nullptr;
            }
        }
    }

    void FrontEndPageRegistry::TakeOff(Level& level, bool letGo)
    {
        PageScene* const shown = std::exchange(level.Shown, nullptr);
        if (!IsAlive(shown))
        {
            return;
        }
        if (letGo && shown->Release())
        {
            leaving.push_back(shown);
            return;
        }
        scenes.Remove(*shown);
    }

    void FrontEndPageRegistry::TakeOff(PageScene* shown)
    {
        if (IsAlive(shown))
        {
            scenes.Remove(*shown);
        }
    }

    bool FrontEndPageRegistry::IsAlive(const PageScene* shown) const noexcept
    {
        return shown && scenes.Contains(shown);
    }
}
