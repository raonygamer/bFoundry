#include <foundry/ui/debug/DebugOverlay.hpp>

#include <foundry/black/AI.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/Container.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/debug/MissionTools.hpp>
#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/input/dualsense/TriggerProfile.hpp>
#include <foundry/text/NativeFont.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/FrontEndPageRegistry.hpp>
#include <foundry/ui/scene/SceneManager.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/RulerTicks.hpp>
#include <foundry/ui/scene/components/Selectable.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <foundry/Logger.hpp>

#include <runner/Input.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace foundry::ui::debug
{
    namespace
    {
        using namespace scene;

        // On the scene's canvas, 1080 lines high: the menus' parts, smaller.
        constexpr float PanelWidth = 560.f;
        constexpr float PanelMargin = 28.f;
        constexpr float RailInset = 10.f;
        constexpr Edges FramePadding = { 34.f, 18.f, 18.f, 18.f };
        constexpr float RowHeight = 26.f;
        constexpr float TabWidth = 96.f;
        constexpr float HeadingSize = 20.f;
        constexpr float TextSize = 16.f;
        constexpr float LabelInset = 10.f;
        constexpr float SelectorBar = 2.f;
        constexpr float Underline = 2.f;
        // Rows a notch of the wheel scrolls.
        constexpr float WheelRows = 3.f;
        // How often the pages loaded and the characters the AI runs are listed again, in
        // seconds.
        constexpr float PagesEvery = 0.5f;
        // The free camera's speeds, in metres a second, which its row steps through.
        constexpr std::array<float, 6> CameraSpeeds = { 2.f, 4.f, 8.f, 16.f, 32.f, 64.f };
        // The rail's ticks, which move down a spacing in the frames the menus' rulers do (the
        // Rolling number& bar's, 20 at 30 a second).
        constexpr float TickSpacing = 12.f;
        constexpr float TickCycle = 20.f / 30.f;
        // The panel's opacity while the game has the input.
        constexpr float LeftOpacity = 0.55f;

        // The front end's curtains and the menus' rows, as the movies colour them.
        constexpr Colour Curtain = RGBA(9, 16, 16, 0xD8);
        constexpr Colour Ink = RGBA(0x6F, 0x91, 0x7C, 0xFF);
        constexpr Colour Faint = RGBA(0x6F, 0x91, 0x7C, 0x80);
        constexpr Colour White = { 1.f, 1.f, 1.f, 1.f };
        constexpr Colour Shaded = { 0.5f, 0.5f, 0.5f, 1.f };

        // The film player's states from its film's start to its end.
        constexpr std::uint32_t FirstPlaying = 2;
        constexpr std::uint32_t LastPlaying = 0x1C;
        // The film that is a random menu background, which has no name of its own.
        constexpr std::uint32_t RandomBackground = 2;

        // Movies of the containers that are not pages: the shared ones, the sounds and the
        // overlays, which the front end does not open as its page.
        constexpr std::array<std::string_view, 14> Parts = { "empty", "core", "corexbox", "common", "commonxbox", "feaudio", "paudio", "loading_screen", "loadoverlayblack", "loadoverlayhard", "loadoverlayeasy", "controllerdisconnected", "hitring", "sniperhud" };

        // The campaign's missions by their level, as Blackout Legacy's debug panel named
        // them; by level, the campaign's order being the game's (black::Mission::levels).
        struct MissionEntry
        {
            std::uint8_t Level;
            std::string_view Name;
        };

        constexpr std::array<MissionEntry, 8> MissionNames = { { { 0, "Veblensk City Streets" }, { 1, "Treneska Border Crossing" }, { 3, "Naszran Foundry" }, { 4, "Tivliz Asylum" }, { 5, "Naszran Town" }, { 6, "Vratska Dockyard" }, { 7, "Graznei Bridge" }, { 8, "Spetriniv Gulag" } } };

        constexpr std::array<std::string_view, 4> Difficulties = { "EASY", "NORMAL", "HARD", "BLACK OPS" };

        std::string OnOff(bool on)
        {
            return on ? "ON" : "OFF";
        }

        // The weapon numbered id, as the game numbers them.
        std::string WeaponName(std::uint32_t id)
        {
            return id < input::WeaponCount ? std::string(input::Weapons[id].Label) : std::format("WEAPON {}", id);
        }

        // A character the AI runs, by its brain's index, from 1.
        std::string Describe(std::uint32_t index, const black::AIBrain& brain)
        {
            return std::format("#{} {}", index + 1, foundry::debug::EnemyDirector::CharacterName(brain.Type));
        }

        // The characters the AI runs, by brain and character, so that a list made of them
        // is made again when another character takes a brain.
        std::vector<std::pair<std::uint32_t, const black::Character*>> GetRunningBrains()
        {
            std::vector<std::pair<std::uint32_t, const black::Character*>> running;
            for (std::uint32_t index = 0; index < foundry::debug::EnemyDirector::BrainCount; index++)
            {
                if (const black::AIBrain* const brain = foundry::debug::EnemyDirector::Brain(index))
                {
                    running.emplace_back(index, brain->Body.Get());
                }
            }
            return running;
        }

        std::string_view MissionName(std::uint8_t level) noexcept
        {
            const auto found = std::ranges::find(MissionNames, level, &MissionEntry::Level);
            return found != MissionNames.end() ? found->Name : std::string_view("?");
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

        bool IsPlaying(const black::FilmPlayer& player) noexcept
        {
            return player.State >= FirstPlaying && player.State <= LastPlaying;
        }

        // The film's name as the table formats it, its region's and language's parts left
        // out: "LO" for "LO_%s_%s".
        std::string FilmName(std::uint32_t film)
        {
            if (film == RandomBackground)
            {
                return "(menu background)";
            }
            const black::FilmEntry* const films = black::FrontEnd::Films.Get();
            const char* const format = films ? films[film].NameFormat.Get() : nullptr;
            if (!format)
            {
                return "?";
            }
            std::string name(format, strnlen(format, 32));
            for (std::size_t part; (part = name.find("_%s")) != std::string::npos;)
            {
                name.erase(part, 3);
            }
            return name;
        }

        // The movies of the containers the front end has loaded that it can open as its page.
        std::vector<std::string> LoadedPages(const black::FrontEnd& frontEnd)
        {
            std::vector<std::string> pages;
            for (const GPointer<const black::Container> container : frontEnd.Containers)
            {
                if (!container || container->Magic != black::Container::Signature || !container->Entries)
                {
                    continue;
                }
                for (std::uint32_t index = 0; index < container->Count; index++)
                {
                    const GPointer<const black::ContainerEntry> entry = container->Entries[index];
                    const char* const name = entry ? entry->Name.Get() : nullptr;
                    if (!name)
                    {
                        continue;
                    }
                    const std::string_view movie(name, strnlen(name, 64));
                    const bool part = std::ranges::any_of(Parts, [movie](std::string_view known)
                    {
                        return SameName(known, movie);
                    });
                    const bool listed = std::ranges::any_of(pages, [movie](const std::string& page)
                    {
                        return SameName(page, movie);
                    });
                    if (!movie.empty() && !part && !listed)
                    {
                        pages.emplace_back(movie);
                    }
                }
            }
            return pages;
        }

        // One of the front end's sounds, as its menus play them, where the game's sound
        // player is there to play it.
        void PlaySound(black::FrontEnd::Sound sound)
        {
            const black::SoundSystem* const system = black::SoundSystem::Get();
            if (black::FrontEnd::PlaySound && system && system->IsPlayable())
            {
                black::FrontEnd::PlaySound(static_cast<std::uint32_t>(sound));
            }
        }

        // What selecting a row did: acted, which SNDSelect says, did nothing, which SNDError
        // says, or played its own sound.
        enum class Outcome : std::uint8_t
        {
            Acted,
            Refused,
            Sounded
        };

        // The menus' selector, open, its box the slot's.
        ButtonSelector GetSelector()
        {
            ButtonSelector made;
            made.Movie = ButtonSelector::Clip::Menu;
            made.Lines = Shaded;
            made.BarWidth = SelectorBar;
            return made;
        }

        Selectable MakeSelectable(std::function<void()> select, std::function<void()> focus, std::function<void()> blur)
        {
            Selectable made;
            made.OnSelect = std::move(select);
            made.OnFocus = std::move(focus);
            made.OnBlur = std::move(blur);
            return made;
        }

        class DebugScene final : public Scene
        {
        public:
            DebugScene(FrontEndPageRegistry& registry, foundry::debug::MissionTools& missionTools, text::NativeFont* nativeFont) :
                pages(registry),
                tools(missionTools),
                font(nativeFont ? TextFont(*nativeFont) : TextFont())
            {
                SetLayer(SceneLayer::Overlay);
                Build();
            }

            bool Back() override
            {
                PlaySound(black::FrontEnd::Sound::Collapse);
                Close();
                return true;
            }

        protected:
            void Update(const FrameTime& time, SceneInput& input) override
            {
                // A click outside the panel gives the input back to the game.
                if (const std::optional<Point> pointer = input.GetPointer(); IsInteractive() && input.IsClicked() && pointer && !OnPanel(*pointer))
                {
                    PlaySound(black::FrontEnd::Sound::Collapse);
                    SetInteractive(false);
                    SetModal(false);
                }
                if (const float opacity = IsInteractive() ? 1.f : LeftOpacity; GetNodes().GetTransform(panel).Opacity != opacity)
                {
                    GetNodes().EditTransform(panel).Opacity = opacity;
                }
                tickPhase = std::fmod(tickPhase + time.Delta * TickSpacing / TickCycle, TickSpacing);
                GetNodes().Edit<RulerTicks>(ticks)->Offset = tickPhase;
                if (pendingFilm)
                {
                    if (black::FrontEndState* const state = black::FrontEndState::Get())
                    {
                        state->Film = *pendingFilm;
                    }
                    pendingFilm.reset();
                }
                // Not from a row's selection, which the rows would go under.
                if (std::exchange(refill, false))
                {
                    FillList();
                }
                if (tab == Tab::Enemies)
                {
                    sincePages += time.Delta;
                    if (sincePages >= PagesEvery)
                    {
                        sincePages = 0.f;
                        if (auto running = GetRunningBrains(); running != listedBrains)
                        {
                            listedBrains = std::move(running);
                            FillList();
                        }
                    }
                }
                if (tab == Tab::Pages)
                {
                    sincePages += time.Delta;
                    if (sincePages >= PagesEvery)
                    {
                        sincePages = 0.f;
                        const black::FrontEnd* const frontEnd = black::FrontEnd::Get();
                        if (std::vector<std::string> loaded = frontEnd ? LoadedPages(*frontEnd) : std::vector<std::string>(); loaded != listedPages)
                        {
                            listedPages = std::move(loaded);
                            FillList();
                        }
                    }
                }
                Refresh();
                Scroll(input);
                pointerMoved = input.IsPointerMoved() || input.IsClicked();
            }

        private:
            enum class Tab : std::uint8_t
            {
                Missions,
                Player,
                Enemies,
                Films,
                Pages
            };

            struct Row
            {
                NodeID Selector;
                NodeID Label;
                NodeID Tag;
                // What the tag says now, asked again each frame.
                std::function<std::string()> Status;
                std::string Shown;
            };

            struct TabButton
            {
                Tab Of;
                NodeID Node;
                NodeID Selector;
                NodeID Label;
                NodeID Underline;
            };

            NodeID AddText(NodeID parent, std::string_view name, std::string value, float size, Colour tint, Point align)
            {
                NodeTree& tree = GetNodes();
                const NodeID node = tree.Create(parent, name);
                Layout& layout = tree.EditLayout(node);
                layout.Width = Length::Fit();
                layout.Height = Length::Fit();
                layout.Align = align;
                tree.Add<Text>(node, Text{ .Value = std::move(value), .Size = size, .Tint = tint, .Align = align, .Font = font });
                return node;
            }

            void SetText(NodeID node, std::string_view value)
            {
                const Text* const shown = GetNodes().IsAlive(node) ? GetNodes().GetComponent<Text>(node) : nullptr;
                if (shown && shown->Value != value)
                {
                    GetNodes().Edit<Text>(node)->Value = value;
                }
            }

            void SetTint(NodeID node, Colour tint)
            {
                const Text* const shown = GetNodes().IsAlive(node) ? GetNodes().GetComponent<Text>(node) : nullptr;
                if (shown && shown->Tint != tint)
                {
                    GetNodes().Edit<Text>(node)->Tint = tint;
                }
            }

            void SetVisible(NodeID node, bool visible)
            {
                if (GetNodes().IsAlive(node) && GetNodes().GetTransform(node).Visible != visible)
                {
                    GetNodes().EditTransform(node).Visible = visible;
                }
            }

            // A row: the menus' selector over it while focused, its label from the left and
            // its tag from the right, over the selector.
            NodeID AddRow(NodeID parent, std::string label, std::function<Outcome()> select, std::function<std::string()> status = {})
            {
                NodeTree& tree = GetNodes();
                const NodeID node = tree.Create(parent, "row");
                Layout& layout = tree.EditLayout(node);
                layout.Height = Length::Fixed(RowHeight);
                const NodeID selector = tree.Create(node, "selector");
                tree.Add<ButtonSelector>(selector, debug::GetSelector());
                tree.EditTransform(selector).Visible = false;
                const NodeID name = AddText(node, "label", std::move(label), TextSize, Ink, { 0.f, 0.5f });
                tree.EditLayout(name).Margin.Left = LabelInset;
                const NodeID tag = AddText(node, "tag", {}, TextSize, Faint, { 1.f, 0.5f });
                tree.EditLayout(tag).Margin.Right = LabelInset;
                tree.Add<Selectable>(node, MakeSelectable([select = std::move(select)]
                {
                    const Outcome outcome = select();
                    if (outcome != Outcome::Sounded)
                    {
                        PlaySound(outcome == Outcome::Acted ? black::FrontEnd::Sound::Proceed : black::FrontEnd::Sound::Cancel);
                    }
                }, [this, selector, name]
                {
                    SetVisible(selector, true);
                    SetTint(name, White);
                    Scrolled();
                }, [this, selector, name]
                {
                    SetVisible(selector, false);
                    SetTint(name, Ink);
                }));
                rows.push_back({ .Selector = selector, .Label = name, .Tag = tag, .Status = std::move(status), .Shown = {} });
                return node;
            }

            void Build()
            {
                NodeTree& tree = GetNodes();
                // The panel, on the left: the curtain, the rail and what it frames, overlaid.
                const NodeID panelNode = tree.Create(tree.GetRoot(), "panel");
                panel = panelNode;
                Layout& panelLayout = tree.EditLayout(panelNode);
                panelLayout.Width = Length::Fixed(PanelWidth);
                panelLayout.Margin = Edges::All(PanelMargin);
                tree.Add<Fill>(tree.Create(panelNode, "curtain"), Fill{ .Tint = Curtain });

                const NodeID rail = tree.Create(panelNode, "rail");
                Layout& railLayout = tree.EditLayout(rail);
                railLayout.Width = Length::Fixed(FramePadding.Left - 2.f * RailInset);
                railLayout.Margin = { RailInset, FramePadding.Top, 0.f, FramePadding.Bottom };
                const NodeID line = tree.Create(rail, "line");
                tree.EditLayout(line).Width = Length::Fixed(SelectorBar);
                tree.Add<Fill>(line, Fill{ .Tint = Shaded });
                ticks = tree.Create(rail, "ticks");
                tree.Add<RulerTicks>(ticks, RulerTicks{ .Tint = Shaded, .Spacing = TickSpacing, .Long = 8.f, .Short = 4.f });

                const NodeID frame = tree.Create(panelNode, "frame");
                tree.EditLayout(frame).Padding = FramePadding;
                tree.Add<Stack>(frame, Stack{ .Spacing = 8.f });

                const NodeID heading = tree.Create(frame, "heading");
                tree.EditLayout(heading).Height = Length::Fit();
                AddText(heading, "title", "DEBUG", HeadingSize, White, { 0.f, 0.5f });
                AddText(heading, "keys", "F7 / ESC", TextSize, Faint, { 1.f, 0.5f });

                const NodeID status = tree.Create(frame, "status");
                tree.EditLayout(status).Height = Length::Fit();
                tree.Add<Stack>(status, Stack{ .Spacing = 2.f });
                gameStatus = AddText(status, "game", {}, TextSize, Ink, {});
                pageStatus = AddText(status, "page", {}, TextSize, Ink, {});
                filmStatus = AddText(status, "film", {}, TextSize, Ink, {});
                notice = AddText(status, "notice", {}, TextSize, White, {});

                const NodeID tabRow = tree.Create(frame, "tabs");
                Layout& tabsLayout = tree.EditLayout(tabRow);
                tabsLayout.Height = Length::Fixed(RowHeight);
                tree.Add<Stack>(tabRow, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = 6.f });
                for (const auto& [of, label] : { std::pair{ Tab::Missions, "MISSIONS" }, std::pair{ Tab::Player, "PLAYER" }, std::pair{ Tab::Enemies, "ENEMIES" }, std::pair{ Tab::Films, "FILMS" }, std::pair{ Tab::Pages, "PAGES" } })
                {
                    const NodeID node = tree.Create(tabRow, label);
                    tree.EditLayout(node).Width = Length::Fixed(TabWidth);
                    const NodeID selector = tree.Create(node, "selector");
                    tree.Add<ButtonSelector>(selector, debug::GetSelector());
                    tree.EditTransform(selector).Visible = false;
                    const NodeID name = AddText(node, "label", label, TextSize, Ink, { 0.5f, 0.5f });
                    const NodeID underline = tree.Create(node, "underline");
                    Layout& underlineLayout = tree.EditLayout(underline);
                    underlineLayout.Height = Length::Fixed(Underline);
                    underlineLayout.Align = { 0.f, 1.f };
                    tree.Add<Fill>(underline, Fill{ .Tint = Shaded });
                    tree.Add<Selectable>(node, MakeSelectable([this, of]
                    {
                        PlaySound(black::FrontEnd::Sound::Map);
                        Show(of);
                    }, [this, selector]
                    {
                        SetVisible(selector, true);
                        Scrolled();
                    }, [this, selector]
                    {
                        SetVisible(selector, false);
                    }));
                    tabs.push_back({ of, node, selector, name, underline });
                }

                const NodeID rule = tree.Create(frame, "rule");
                tree.EditLayout(rule).Height = Length::Fixed(1.f);
                tree.Add<Fill>(rule, Fill{ .Tint = Faint });

                // What shows of the list, and the list, which scrolls up in it.
                view = tree.Create(frame, "view");
                list = tree.Create(view, "list");
                tree.EditLayout(list).Height = Length::Fit();
                tree.Add<Stack>(list, Stack{});
                Show(Tab::Missions);
            }

            void Show(Tab opened)
            {
                tab = opened;
                sincePages = PagesEvery;
                for (const TabButton& button : tabs)
                {
                    const bool shown = button.Of == opened;
                    SetTint(button.Label, shown ? White : Ink);
                    SetVisible(button.Underline, shown);
                }
                quiet = true;
                FillList();
                const auto selected = std::ranges::find(tabs, opened, &TabButton::Of);
                if (selected != tabs.end())
                {
                    Focus(selected->Node);
                }
                quiet = false;
            }

            // SNDChange, as the focus moves, but not where the overlay moves it itself.
            void Scrolled()
            {
                if (!quiet)
                {
                    PlaySound(black::FrontEnd::Sound::Scroll);
                }
            }

            // The list's rows, as the tab has them.
            void FillList()
            {
                NodeTree& tree = GetNodes();
                // The focus off the rows that go, onto the tab, quietly.
                if (const NodeID focusedNode = this->GetFocused(); focusedNode && tree.Parent(focusedNode) == list)
                {
                    const bool wasQuiet = quiet;
                    quiet = true;
                    const auto selected = std::ranges::find(tabs, tab, &TabButton::Of);
                    Focus(selected != tabs.end() ? selected->Node : NodeID{});
                    quiet = wasQuiet;
                }
                while (const NodeID child = tree.FirstChild(list))
                {
                    tree.Destroy(child);
                }
                rows.clear();
                scroll = 0.f;
                switch (tab)
                {
                case Tab::Missions:
                    FillMissions();
                    break;
                case Tab::Player:
                    FillPlayer();
                    break;
                case Tab::Enemies:
                    FillEnemies();
                    break;
                case Tab::Films:
                    FillFilms();
                    break;
                case Tab::Pages:
                    FillPages();
                    break;
                }
            }

            void FillMissions()
            {
                AddRow(list, "DIFFICULTY", []
                {
                    black::Game* const game = black::Game::Get();
                    if (!game)
                    {
                        return Outcome::Refused;
                    }
                    game->Difficulty = (game->Difficulty + 1) % Difficulties.size();
                    return Outcome::Acted;
                }, []
                {
                    const black::Game* const game = black::Game::Get();
                    return game && game->Difficulty < Difficulties.size() ? std::string(Difficulties[game->Difficulty]) : std::string();
                });
                // In the campaign's order, as the game's mission selector lists them.
                const std::uint8_t* const order = black::Mission::Levels.Get();
                for (std::size_t index = 0; index < black::Mission::Count; index++)
                {
                    const std::uint8_t level = order ? order[index] : MissionNames[index].Level;
                    AddRow(list, std::format("{}  {}", index + 1, MissionName(level)), [this, level]
                    {
                        return StartMission(level);
                    }, [level]
                    {
                        const black::Game* const game = black::Game::Get();
                        return std::string(game && game->IsInMission() && game->Level == level ? "PLAYING" : "");
                    });
                }
            }

            // Starts the mission at level from its first stage, as the mission selector and
            // the pause menu's RESTART do: from the front end through the level's opening
            // film, in a mission at once. The overlay closes, so the game takes its input.
            Outcome StartMission(std::uint8_t level)
            {
                black::Game* const game = black::Game::Get();
                const black::FrontEnd* const frontEnd = black::FrontEnd::Get();
                if (!game || !frontEnd || !frontEnd->Ready)
                {
                    noticeText = "not now: the game is between states";
                    return Outcome::Refused;
                }
                if (*black::Input::Map == 0)
                {
                    noticeText = "press start first";
                    return Outcome::Refused;
                }
                const bool fromFrontEnd = game->IsInFrontEnd();
                if (fromFrontEnd && (frontEnd->PageState != black::FrontEnd::RunningPage || frontEnd->Requested == 1 || frontEnd->Leaving != 0))
                {
                    noticeText = "not now: the front end is changing pages";
                    return Outcome::Refused;
                }
                if (!fromFrontEnd && !game->IsInMission())
                {
                    noticeText = "not now: the game is loading";
                    return Outcome::Refused;
                }
                game->Level = level;
                game->Stage = 1;
                game->NewMission = 1;
                Logger::Info("ui: debug: mission {} ({}) from {}", level, MissionName(level), fromFrontEnd ? "front end" : "mission");
                Close();
                // Before the game changes state under it.
                PlaySound(black::FrontEnd::Sound::Proceed);
                if (fromFrontEnd)
                {
                    black::Mission::StartNew(GPointer<const char>());
                }
                else
                {
                    black::Mission::Restart(GPointer<const char>());
                }
                return Outcome::Sounded;
            }

            // Gives the input back to the game, the overlay left shown, as a click outside it
            // does: so that the camera flies, or looks around with what it carries.
            void Leave()
            {
                SetInteractive(false);
                SetModal(false);
            }

            void FillPlayer()
            {
                foundry::debug::FreeCamera& camera = tools.GetCamera();
                foundry::debug::PlayerDirector& player = tools.GetPlayer();
                AddRow(list, "FREE CAMERA", [this, &camera]
                {
                    if (camera.IsFlying())
                    {
                        camera.SetFlying(false);
                        return Outcome::Acted;
                    }
                    if (!camera.SetFlying(true))
                    {
                        noticeText = "not now: no mission camera";
                        return Outcome::Refused;
                    }
                    noticeText = "flying: mouse, WASD, SPACE / CTRL, SHIFT faster; F7 for the overlay";
                    Leave();
                    return Outcome::Acted;
                }, [&camera]
                {
                    return camera.IsAvailable() || camera.IsFlying() ? OnOff(camera.IsFlying()) : std::string("-");
                });
                AddRow(list, "CAMERA SPEED", [&camera]
                {
                    const auto next = std::ranges::upper_bound(CameraSpeeds, camera.GetSpeed());
                    camera.SetSpeed(next != CameraSpeeds.end() ? *next : CameraSpeeds.front());
                    return Outcome::Acted;
                }, [&camera]
                {
                    return std::format("{:g} M/S", camera.GetSpeed());
                });
                AddRow(list, "MOVE TO CAMERA", [this, &player]
                {
                    if (!player.MoveToCamera())
                    {
                        noticeText = "not now: no player or camera";
                        return Outcome::Refused;
                    }
                    return Outcome::Acted;
                });
                AddRow(list, "INVULNERABLE", [&player]
                {
                    player.SetInvulnerable(!player.IsInvulnerable());
                    return Outcome::Acted;
                }, [&player]
                {
                    return OnOff(player.IsInvulnerable());
                });
                AddRow(list, "ENDLESS AMMO", [&player]
                {
                    player.SetEndlessAmmo(!player.HasEndlessAmmo());
                    return Outcome::Acted;
                }, [&player]
                {
                    return OnOff(player.HasEndlessAmmo());
                });
                AddRow(list, "HEAL", [&player]
                {
                    return player.Heal() ? Outcome::Acted : Outcome::Refused;
                }, [&player]
                {
                    const black::Character* const character = foundry::debug::PlayerDirector::GetPlayer();
                    return character ? std::format("{:.0f} / {:.0f}", character->Health, player.GetMostHealth()) : std::string("-");
                });
            }

            void FillEnemies()
            {
                foundry::debug::EnemyDirector& enemies = tools.GetEnemies();
                if (chosen && !foundry::debug::EnemyDirector::Brain(*chosen))
                {
                    chosen.reset();
                }
                if (chosen)
                {
                    FillCharacter(*chosen);
                    return;
                }
                AddRow(list, "FREEZE ALL", [&enemies]
                {
                    enemies.SetFrozenAll(!enemies.IsAllFrozen());
                    return Outcome::Acted;
                }, [&enemies]
                {
                    return OnOff(enemies.IsAllFrozen());
                });
                AddRow(list, "AI IGNORES ME", [&enemies]
                {
                    enemies.SetIgnoringPlayer(!enemies.IsIgnoringPlayer());
                    return Outcome::Acted;
                }, [&enemies]
                {
                    return OnOff(enemies.IsIgnoringPlayer());
                });
                AddRow(list, "REMOVE ALL ENEMIES", [this, &enemies]
                {
                    const std::uint32_t removed = enemies.RemoveEnemies();
                    noticeText = std::format("removed {}", removed);
                    return removed != 0 ? Outcome::Acted : Outcome::Refused;
                });
                for (const auto& [index, body] : listedBrains)
                {
                    const black::AIBrain* const brain = foundry::debug::EnemyDirector::Brain(index);
                    if (!brain)
                    {
                        continue;
                    }
                    AddRow(list, Describe(index, *brain), [this, index]
                    {
                        if (!foundry::debug::EnemyDirector::Brain(index))
                        {
                            return Outcome::Refused;
                        }
                        chosen = index;
                        refill = true;
                        return Outcome::Acted;
                    }, [this, index]
                    {
                        return CharacterStatus(index);
                    });
                }
            }

            // A character's health, how it fires and what was set for it.
            std::string CharacterStatus(std::uint32_t index) const
            {
                const black::AIBrain* const brain = foundry::debug::EnemyDirector::Brain(index);
                if (!brain)
                {
                    return "GONE";
                }
                const foundry::debug::EnemyDirector& enemies = tools.GetEnemies();
                std::string status = brain->Body->LifeState == black::Character::Alive ? std::format("{:.0f} HP  {}", brain->Body->Health, foundry::debug::EnemyDirector::Firing(*brain)) : std::string("DOWN");
                if (enemies.IsFrozen(index))
                {
                    status += "  FROZEN";
                }
                if (enemies.GetCarried() == index)
                {
                    status += "  CARRIED";
                }
                return status;
            }

            std::string TargetName(std::int32_t target) const
            {
                using foundry::debug::EnemyDirector;
                if (target == EnemyDirector::PlayerTarget)
                {
                    return "ME";
                }
                if (target == EnemyDirector::PointTarget)
                {
                    return "A POINT";
                }
                const black::AIBrain* const brain = target >= 0 ? EnemyDirector::Brain(static_cast<std::uint32_t>(target)) : nullptr;
                return brain ? Describe(static_cast<std::uint32_t>(target), *brain) : std::string("NOBODY");
            }

            // The rows for one character the AI runs, by its brain's index.
            void FillCharacter(std::uint32_t index)
            {
                using foundry::debug::EnemyDirector;
                EnemyDirector& enemies = tools.GetEnemies();
                const black::AIBrain* const selectedBrain = EnemyDirector::Brain(index);
                AddRow(list, std::format("< {}", Describe(index, *selectedBrain)), [this]
                {
                    chosen.reset();
                    refill = true;
                    return Outcome::Acted;
                }, [this, index]
                {
                    return CharacterStatus(index);
                });
                AddRow(list, "TARGETS", []
                {
                    return Outcome::Refused;
                }, [this, index]
                {
                    const black::AIBrain* const brain = EnemyDirector::Brain(index);
                    return brain ? TargetName(EnemyDirector::Target(*brain)) : std::string();
                });
                AddRow(list, "FREEZE", [&enemies, index]
                {
                    return enemies.SetFrozen(index, !enemies.IsFrozen(index)) ? Outcome::Acted : Outcome::Refused;
                }, [&enemies, index]
                {
                    return OnOff(enemies.IsFrozen(index));
                });
                AddRow(list, "CARRY", [this, &enemies, index]
                {
                    if (enemies.GetCarried() == index)
                    {
                        enemies.SetCarried(std::nullopt);
                        return Outcome::Acted;
                    }
                    if (!enemies.SetCarried(index))
                    {
                        return Outcome::Refused;
                    }
                    noticeText = "carrying: look around to move it; F7 for the overlay";
                    Leave();
                    return Outcome::Acted;
                }, [&enemies, index]
                {
                    return OnOff(enemies.GetCarried() == index);
                });
                AddRow(list, "BRING HERE", [&enemies, index]
                {
                    return enemies.Bring(index) ? Outcome::Acted : Outcome::Refused;
                });
                AddRow(list, "GO TO", [&enemies, index]
                {
                    return enemies.Visit(index) ? Outcome::Acted : Outcome::Refused;
                });
                AddRow(list, "HEAL", [&enemies, index]
                {
                    return enemies.Heal(index) ? Outcome::Acted : Outcome::Refused;
                });
                // Its own choice, the player, then each other character, in turn.
                AddRow(list, "SET TARGET", [this, &enemies, index]
                {
                    std::vector<std::int32_t> choices = { EnemyDirector::NoTarget, EnemyDirector::PlayerTarget };
                    for (const auto& [other, body] : GetRunningBrains())
                    {
                        if (other != index)
                        {
                            choices.push_back(static_cast<std::int32_t>(other));
                        }
                    }
                    const auto current = std::ranges::find(choices, enemies.ForcedTarget(index));
                    const std::int32_t next = current != choices.end() && current + 1 != choices.end() ? *(current + 1) : choices.front();
                    if (!enemies.SetTarget(index, next))
                    {
                        noticeText = "target not taken yet";
                        return Outcome::Refused;
                    }
                    return Outcome::Acted;
                }, [this, &enemies, index]
                {
                    const std::int32_t forced = enemies.ForcedTarget(index);
                    return forced == EnemyDirector::NoTarget ? std::string("ITS OWN CHOICE") : TargetName(forced);
                });
                AddRow(list, "REMOVE", [this, &enemies, index]
                {
                    if (!enemies.Remove(index))
                    {
                        return Outcome::Refused;
                    }
                    chosen.reset();
                    refill = true;
                    return Outcome::Acted;
                });
                const black::WeaponDatabase* const database = black::WeaponDatabase::Current ? black::WeaponDatabase::Get() : nullptr;
                const std::uint32_t weapons = database && database->Table ? database->Table->Count : 0;
                for (std::uint32_t weapon = 0; weapon < weapons; weapon++)
                {
                    AddRow(list, std::format("WEAPON  {}", WeaponName(weapon)), [this, &enemies, index, weapon]
                    {
                        if (!enemies.Arm(index, weapon))
                        {
                            noticeText = std::format("{} is not loaded in this level", WeaponName(weapon));
                            return Outcome::Refused;
                        }
                        return Outcome::Acted;
                    }, [index, weapon]
                    {
                        const black::AIBrain* const brain = EnemyDirector::Brain(index);
                        const black::WeaponInstance* const held = brain ? brain->Body->Weapon.Get() : nullptr;
                        return std::string(held && held->ID == weapon ? "HELD" : "");
                    });
                }
            }

            void FillFilms()
            {
                AddRow(list, "STOP", [this]
                {
                    black::FrontEndState* const state = GetFilmState();
                    if (!state)
                    {
                        return Outcome::Refused;
                    }
                    state->Film = 0;
                    return Outcome::Acted;
                });
                AddRow(list, "SKIP", [this]
                {
                    black::FrontEndState* const state = GetFilmState();
                    if (!state || !IsPlaying(state->Films))
                    {
                        return Outcome::Refused;
                    }
                    state->Films.Skip = 1;
                    return Outcome::Acted;
                });
                AddRow(list, "RESTART", [this]
                {
                    black::FrontEndState* const state = GetFilmState();
                    if (!state || state->StartedFilm == 0)
                    {
                        return Outcome::Refused;
                    }
                    Play(*state, state->StartedFilm);
                    return Outcome::Acted;
                });
                AddRow(list, "LOOP", [this]
                {
                    black::FrontEndState* const state = GetFilmState();
                    if (!state)
                    {
                        return Outcome::Refused;
                    }
                    state->LoopFilm = state->LoopFilm ? 0 : 1;
                    return Outcome::Acted;
                }, []
                {
                    const black::FrontEndState* const state = black::FrontEndState::Get();
                    return state ? std::string(state->LoopFilm ? "ON" : "OFF") : std::string();
                });
                for (std::uint32_t film = 1; film < black::FrontEnd::FilmCount; film++)
                {
                    AddRow(list, std::format("{:02}  {}", film, FilmName(film)), [this, film]
                    {
                        black::FrontEndState* const state = GetFilmState();
                        if (!state)
                        {
                            return Outcome::Refused;
                        }
                        Play(*state, film);
                        return Outcome::Acted;
                    }, [film]
                    {
                        const black::FrontEndState* const state = black::FrontEndState::Get();
                        if (state && state->StartedFilm == film && IsPlaying(state->Films))
                        {
                            return std::string("PLAYING");
                        }
                        const black::FilmEntry* const films = black::FrontEnd::Films.Get();
                        return std::string(films && films[film].Background ? "BACKGROUND" : "");
                    });
                }
            }

            void FillPages()
            {
                AddRow(list, "NATIVE PAGES", [this]
                {
                    pages.SetBypassed(!pages.IsBypassed());
                    return Outcome::Acted;
                }, [this]
                {
                    return std::string(pages.IsBypassed() ? "OFF" : "ON");
                });
                for (const std::string& page : listedPages)
                {
                    AddRow(list, page, [page]
                    {
                        black::FrontEnd* const frontEnd = black::FrontEnd::Get();
                        return frontEnd && frontEnd->Ready && frontEnd->Open(page) ? Outcome::Acted : Outcome::Refused;
                    }, [this, page]
                    {
                        const black::FrontEnd* const frontEnd = black::FrontEnd::Get();
                        if (frontEnd && SameName(frontEnd->GetPage(), page))
                        {
                            return std::string("SHOWN");
                        }
                        return std::string(pages.IsReplaced(page) ? "NATIVE" : "");
                    });
                }
            }

            // The front end's state while the front end runs, which plays the films; none in
            // a mission.
            static black::FrontEndState* GetFilmState() noexcept
            {
                return black::FrontEnd::Get() ? black::FrontEndState::Get() : nullptr;
            }

            // Starts film; where it is the one started, stops it first, for a frame, so that
            // the update starts it again.
            void Play(black::FrontEndState& state, std::uint32_t film)
            {
                if (state.StartedFilm == film)
                {
                    state.Film = 0;
                    pendingFilm = film;
                }
                else
                {
                    state.Film = film;
                }
            }

            // The status lines and the rows' tags as they are now.
            void Refresh()
            {
                const black::Game* const game = black::Game::Get();
                if (!game)
                {
                    SetText(gameStatus, "GAME  -");
                }
                else if (game->IsInMission())
                {
                    SetText(gameStatus, std::format("GAME  MISSION  {} (level {}, stage {})  {}", MissionName(game->Level), game->Level, game->Stage, game->Difficulty < Difficulties.size() ? Difficulties[game->Difficulty] : "?"));
                }
                else
                {
                    SetText(gameStatus, game->IsInFrontEnd() ? "GAME  FRONT END" : "GAME  LOADING");
                }
                SetText(notice, noticeText);
                const black::FrontEnd* const frontEnd = black::FrontEnd::Get();
                if (!frontEnd)
                {
                    SetText(pageStatus, "PAGE  (front end not running)");
                }
                else
                {
                    const std::string_view page = frontEnd->GetPage();
                    const std::string_view requested = frontEnd->GetRequested();
                    std::string line = std::format("PAGE  {}  {}", page.empty() ? "-" : page, pages.IsReplaced(page) && !pages.IsBypassed() ? "NATIVE" : "MOVIE");
                    if (!requested.empty())
                    {
                        line += std::format("  > {}", requested);
                    }
                    SetText(pageStatus, line);
                }
                const black::FrontEndState* const state = frontEnd ? black::FrontEndState::Get() : nullptr;
                if (!state)
                {
                    SetText(filmStatus, "FILM  -");
                }
                else
                {
                    const black::FilmPlayer& player = state->Films;
                    const std::string_view name(player.Name, strnlen(player.Name, sizeof(player.Name)));
                    SetText(filmStatus, IsPlaying(player) ? std::format("FILM  {:02} {}  STATE {:#04x}", state->StartedFilm, name, player.State) : std::string("FILM  stopped"));
                }
                for (Row& shown : rows)
                {
                    if (!shown.Status)
                    {
                        continue;
                    }
                    if (std::string status = shown.Status(); status != shown.Shown)
                    {
                        SetText(shown.Tag, status);
                        shown.Shown = std::move(status);
                    }
                }
            }

            // Whether point, in canvas units, falls on the panel as it is drawn.
            bool OnPanel(Point point) const
            {
                const NodeTree& tree = GetNodes();
                Affine inverse;
                if (!tree.World(panel).Invert(inverse))
                {
                    return false;
                }
                const Point local = inverse.Apply(point);
                const Point size = tree.Slot(panel).GetSize();
                return local.X >= 0.f && local.Y >= 0.f && local.X <= size.X && local.Y <= size.Y;
            }

            // The wheel scrolls the list; the keys scroll it to the focus.
            void Scroll(const SceneInput& input)
            {
                NodeTree& tree = GetNodes();
                const Rect& viewport = tree.Slot(view);
                const float most = std::max(tree.Slot(list).Height - viewport.Height, 0.f);
                if (input.GetWheel() != 0 && input.GetPointer())
                {
                    scroll -= static_cast<float>(input.GetWheel()) * WheelRows * RowHeight;
                }
                const NodeID focusedNode = this->GetFocused();
                if (focusedNode != focused && !pointerMoved && focusedNode && tree.Parent(focusedNode) == list)
                {
                    const Rect& at = tree.Slot(focusedNode);
                    if (at.Y < scroll)
                    {
                        scroll = at.Y;
                    }
                    else if (at.Y + at.Height > scroll + viewport.Height)
                    {
                        scroll = at.Y + at.Height - viewport.Height;
                    }
                }
                focused = focusedNode;
                scroll = std::clamp(scroll, 0.f, most);
                const Point scrolled = { 0.f, -scroll };
                if (tree.GetTransform(list).Translation != scrolled)
                {
                    tree.EditTransform(list).Translation = scrolled;
                }
                const std::optional<Rect> clip = Rect{ 0.f, 0.f, viewport.Width, viewport.Height };
                if (tree.GetTransform(view).Clip != clip)
                {
                    tree.EditTransform(view).Clip = clip;
                }
            }

            FrontEndPageRegistry& pages;
            foundry::debug::MissionTools& tools;
            TextFont font;
            Tab tab = Tab::Missions;
            std::vector<TabButton> tabs;
            std::vector<Row> rows;
            NodeID panel;
            NodeID ticks;
            float tickPhase = 0.f;
            NodeID gameStatus;
            NodeID pageStatus;
            NodeID filmStatus;
            NodeID notice;
            std::string noticeText;
            NodeID view;
            NodeID list;
            float scroll = 0.f;
            NodeID focused;
            bool pointerMoved = false;
            std::vector<std::string> listedPages;
            std::vector<std::pair<std::uint32_t, const black::Character*>> listedBrains;
            // The character the ENEMIES tab shows, by its brain's index.
            std::optional<std::uint32_t> chosen;
            // The rows are to be made again at the next update.
            bool refill = false;
            float sincePages = 0.f;
            std::optional<std::uint32_t> pendingFilm;
            // While the overlay moves the focus itself, which sounds nothing.
            bool quiet = false;
        };
    }

    DebugOverlay::DebugOverlay(FrameEnd& frameEnd, scene::SceneManager& sceneManager, FrontEndPageRegistry& registry, foundry::debug::MissionTools& missionTools, runner::Input* hostInput, text::NativeFont* nativeFont) :
        scenes(sceneManager),
        pages(registry),
        tools(missionTools),
        input(hostInput),
        font(nativeFont)
    {
        frameEnd.Add("the debug overlay", [this]
        {
            Frame();
        });
    }

    DebugOverlay::~DebugOverlay()
    {
        if (IsOpen())
        {
            scenes.Remove(*shown);
        }
    }

    bool DebugOverlay::IsOpen() const noexcept
    {
        return shown && scenes.Contains(shown);
    }

    void DebugOverlay::Frame()
    {
        // Closed by Back: forgotten at once, before another scene can be made where it was.
        if (shown && !scenes.Contains(shown))
        {
            shown = nullptr;
        }
        if (!input)
        {
            return;
        }
        const bool toggleHeld = input->IsKeyHeld(input::keys::F7);
        const bool pressed = toggleHeld && !held;
        held = toggleHeld;
        if (!pressed)
        {
            return;
        }
        if (IsOpen() && !shown->IsInteractive())
        {
            // Shown but left: focused again.
            PlaySound(black::FrontEnd::Sound::Expand);
            shown->SetInteractive(true);
            shown->SetModal(true);
            return;
        }
        if (IsOpen())
        {
            PlaySound(black::FrontEnd::Sound::Collapse);
            scenes.Remove(*shown);
            shown = nullptr;
            Logger::Info("ui: debug overlay closed");
            return;
        }
        shown = &scenes.Push<DebugScene>(pages, tools, font);
        PlaySound(black::FrontEnd::Sound::Expand);
        Logger::Info("ui: debug overlay open");
    }
}
