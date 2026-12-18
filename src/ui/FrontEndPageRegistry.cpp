#include <foundry/ui/FrontEndPageRegistry.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Padding.hpp>
#include <foundry/apt/AptValue.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/FrontEndUpdate.hpp>
#include <foundry/ui/PageEvents.hpp>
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
        /// Stack prefix at aptLoadMovie entry.
        ///
        /// @note The loader at 0x122330 passes the level in EAX and the movie name on the stack, after the return
        ///       address.
        struct LoadMovieFrame
        {
            Padding<4> Unknown0;        ///< Return address pushed by the caller.
            GPointer<const char> Movie; ///< Guest argument replaced with the empty movie on substitution.
        };

        static_assert(offsetof(LoadMovieFrame, Movie) == 4);

        /// Common stack prefix of AptCallFunction and AptCallFunctionWithValues.
        ///
        /// @note SetupResults pushes the appearance and row at 0x11F83D and passes the level in EAX.
        struct PageCallFrame
        {
            Padding<4> Unknown0;                                 ///< Return address.
            GPointer<const char> Method;                         ///< Method on the receiving clip.
            GPointer<char> Result;                               ///< Optional output.
            std::int32_t Count;                                  ///< Number of arguments that follow.
            std::array<GPointer<const apt::Value>, 2> Arguments; ///< Borrowed arguments.
        };

        static_assert(offsetof(PageCallFrame, Arguments) == 16);

        /// Arguments to AptSetVariable at entry (0x101790).
        struct SetVariableFrame
        {
            Padding<4> Unknown0;        ///< Return address.
            GPointer<const char> Path;  ///< Qualified level and property.
            GPointer<const char> Value; ///< Text representation of the value.
        };

        static_assert(offsetof(SetVariableFrame, Value) == 8);

        /// Ending BLACK adds to a movie name for its widescreen variant.
        constexpr std::string_view WideSuffix = "_wide";
        /// Prefix before a decimal level number.
        ///
        /// @note BLACK stores each load path at FrontEnd + 0x38BF + level * 10.
        constexpr std::string_view LevelPrefix = "_level";

        /// Point at which the front end can advance to the next page.
        ///
        /// @note BLACK's update at 0x124330 keeps the front end in EBP. At 0x124487 it reads EAX from
        ///       [EBP+0x388C], compares it with 1 and branches away if unequal. Leaving 2 waits for the closing
        ///       movie.
        constexpr game::CodeSite LeavingCheck = { 0x00124487, "8B 85 8C 38 00 00 83 F8 01 0F 85" };
        /// Leaving value that passes the comparison at LeavingCheck.
        constexpr std::uint32_t Gone = 1;
        /// PageState before PagePrepare signals that the page is running.
        constexpr std::uint32_t PageLoaded = 1;

        /// Bounds a borrowed guest string for a movie or level lookup.
        ///
        /// @param text Address of the mapped name.
        /// @return Up to 64 bytes before the first NUL, empty for null.
        std::string_view View(const char* text) noexcept
        {
            return text ? std::string_view(text, strnlen(text, 64)) : std::string_view();
        }

        /// Compares movie names ignoring ASCII case.
        ///
        /// @param left First spelling.
        /// @param right Second spelling.
        /// @return True for identical lengths and case-folded bytes.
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

        /// Maps a loaded movie to its registry key.
        ///
        /// @param loaded Exact name passed to Apt.
        /// @return A view of the original name with a final _wide removed.
        std::string_view MovieOf(std::string_view loaded) noexcept
        {
            return loaded.ends_with(WideSuffix) ? loaded.substr(0, loaded.size() - WideSuffix.size()) : loaded;
        }

        /// Parses a complete Apt level path.
        ///
        /// @param path Path such as _level4.
        /// @return Unsigned level, or no value for a missing prefix, invalid number, overflow or trailing text.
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
        if (black::AptSetVariable)
        {
            hooks.HookInstruction(black::AptSetVariable.GetAddress(), [this](bjit::hook::InstructionContext& context)
            {
                constexpr std::string_view Property = "._visible";
                const auto* call = bjit::guest::ToPointer<const SetVariableFrame>(context.GetRegister(bjit::guest::Register::ESP));
                auto path = View(call->Path.Get());
                if (!path.ends_with(Property))
                {
                    return;
                }
                path.remove_suffix(Property.size());
                const auto level = LevelOf(path);
                if (level && *level < LevelCount && levels[*level].Deferred)
                {
                    SetVisible(*level, View(call->Value.Get()) == "1");
                }
            });
        }
        if (black::AptCallFunction)
        {
            // The normal player (0x20F102) and its alternate completion path (0x20F132)
            // both notify the current level through this entry.
            hooks.HookInstruction(black::AptCallFunction.GetAddress(), [this](bjit::hook::InstructionContext& context)
            {
                using bjit::guest::Register;
                const auto* call = bjit::guest::ToPointer<const PageCallFrame>(context.GetRegister(Register::ESP));
                if (call->Count != 0)
                {
                    return;
                }
                const auto method = View(call->Method.Get());
                if (method == "Update" || method == "Prepare" || method == "Release" || method == "Destruct")
                {
                    return;
                }
                const auto level = LevelOf(View(bjit::guest::ToPointer<const char>(context.GetRegister(Register::EAX))));
                if (auto* target = level ? Shown(*level) : nullptr)
                {
                    PageSignal signal;
                    signal.Scene = target;
                    signal.Method = method;
                    events.Publish(signal);
                }
            });
        }
        if (black::AptCallFunctionWithValues)
        {
            hooks.HookInstruction(black::AptCallFunctionWithValues.GetAddress(), [this](bjit::hook::InstructionContext& context)
            {
                using bjit::guest::Register;
                const auto* call = bjit::guest::ToPointer<const PageCallFrame>(context.GetRegister(Register::ESP));
                if (call->Count != 2)
                {
                    return;
                }
                const auto level = LevelOf(View(bjit::guest::ToPointer<const char>(context.GetRegister(Register::EAX))));
                auto* scene = level ? Shown(*level) : nullptr;
                if (!scene || !std::ranges::all_of(call->Arguments, [](auto value)
                {
                    return value && value->GetType() == apt::ValueType::Integer;
                }))
                {
                    return;
                }
                PageIntegerCall event;
                event.Scene = scene;
                event.Method = View(call->Method.Get());
                event.First = call->Arguments[0].As<const apt::Integer>()->Number;
                event.Second = call->Arguments[1].As<const apt::Integer>()->Number;
                events.Publish(event);
            });
        }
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
        Register({ .Movie = std::move(movie), .Make = std::move(factory), .OnShow = {} });
    }

    void FrontEndPageRegistry::ReplaceOnShow(std::string movie, std::function<std::unique_ptr<PageScene>()> factory)
    {
        Register({ .Movie = std::move(movie), .Make = {}, .OnShow = std::move(factory) });
    }

    void FrontEndPageRegistry::Register(Entry replacement)
    {
        const auto found = std::ranges::find_if(entries, [&](const Entry& entry)
        {
            return SameName(entry.Movie, replacement.Movie);
        });
        if (found != entries.end())
        {
            *found = std::move(replacement);
            return;
        }
        entries.push_back(std::move(replacement));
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
                level.Deferred = false;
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
        return found != entries.end() && (found->Make || found->OnShow) ? &*found : nullptr;
    }

    bool FrontEndPageRegistry::Load(std::uint32_t index, std::string_view movie, GPointer<const char> loaded)
    {
        Level& level = levels[index];
        // A movie loaded onto a level replaces the one there at once, as Apt does: only the
        // front end's leave lets a page play out.
        TakeOff(level);
        level.Movie = movie;
        level.Prepared = false;
        level.Deferred = false;
        const Entry* const entry = Find(movie);
        if (!entry || bypassed)
        {
            return false;
        }
        if (entry->OnShow)
        {
            level.Deferred = black::AptSetVariable && index != PageLevel;
            return level.Deferred;
        }
        std::unique_ptr<PageScene> made = entry->Make(loaded);
        if (!made)
        {
            Logger::Debug("ui: page {}: no scene, movie shown", movie);
            return false;
        }
        Show(level, std::move(made));
        black::FrontEnd::RegisterMenuSounds();
        Logger::Debug("ui: page {} level {}", movie, index);
        return true;
    }

    void FrontEndPageRegistry::SetVisible(std::uint32_t index, bool visible)
    {
        Level& level = levels[index];
        if (!visible)
        {
            TakeOff(level);
            return;
        }
        if (IsAlive(level.Shown))
        {
            return;
        }
        const auto* entry = Find(level.Movie);
        if (entry && entry->OnShow)
        {
            const auto make = entry->OnShow;
            if (auto made = make())
            {
                Show(level, std::move(made));
            }
        }
    }

    void FrontEndPageRegistry::Show(Level& level, std::unique_ptr<PageScene> made)
    {
        PageSceneMade event(level.Movie, *made);
        events.Publish(event);
        level.Shown = &static_cast<PageScene&>(scenes.Push(std::move(made)));
        if (&level != &levels[PageLevel])
        {
            Opened(level);
        }
    }

    void FrontEndPageRegistry::Opened(Level& level)
    {
        PageSceneOpened event(level.Movie, static_cast<std::uint32_t>(&level - levels.data()), *level.Shown);
        events.Publish(event);
    }

    void FrontEndPageRegistry::Update(black::FrontEnd& frontEnd)
    {
        Level& page = levels[PageLevel];
        if (IsAlive(page.Shown) && page.Shown->nextScene && frontEnd.PageState == black::FrontEnd::RunningPage && frontEnd.GetRequested().empty() && (!page.Shown->playingOut || page.Shown->IsPlayedOut()))
        {
            auto next = std::move(page.Shown->nextScene);
            TakeOff(page);
            Show(page, std::move(next));
            page.Shown->Prepare(frontEnd);
            Opened(page);
        }
        // The empty movie has no PagePrepare to say the page runs.
        if (IsAlive(page.Shown) && !page.Prepared && frontEnd.PageState == PageLoaded && SameName(frontEnd.GetPage(), page.Movie))
        {
            page.Prepared = true;
            page.Shown->Prepare(frontEnd);
            frontEnd.PageState = black::FrontEnd::RunningPage;
            Opened(page);
        }
        for (const Level& level : levels)
        {
            if (IsAlive(level.Shown) && !level.Shown->nextScene)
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
        PageSceneLeaving event(level.Movie, static_cast<std::uint32_t>(&level - levels.data()), *shown);
        events.Publish(event);
        if (letGo && (shown->nextScene ? shown->playingOut : shown->Release()))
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
