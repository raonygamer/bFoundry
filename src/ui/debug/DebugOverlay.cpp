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
        constexpr Colour Curtain = rgba(9, 16, 16, 0xD8);
        constexpr Colour Ink = rgba(0x6F, 0x91, 0x7C, 0xFF);
        constexpr Colour Faint = rgba(0x6F, 0x91, 0x7C, 0x80);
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
        struct MissionName
        {
            std::uint8_t Level;
            std::string_view Name;
        };

        constexpr std::array<MissionName, 8> Missions = { { { 0, "Veblensk City Streets" }, { 1, "Treneska Border Crossing" }, { 3, "Naszran Foundry" }, { 4, "Tivliz Asylum" }, { 5, "Naszran Town" }, { 6, "Vratska Dockyard" }, { 7, "Graznei Bridge" }, { 8, "Spetriniv Gulag" } } };

        constexpr std::array<std::string_view, 4> Difficulties = { "EASY", "NORMAL", "HARD", "BLACK OPS" };

        std::string onOff(bool on)
        {
            return on ? "ON" : "OFF";
        }

        // The weapon numbered id, as the game numbers them.
        std::string weaponName(std::uint32_t id)
        {
            return id < input::WeaponCount ? std::string(input::Weapons[id].Label) : std::format("WEAPON {}", id);
        }

        // A character the AI runs, by its brain's index, from 1.
        std::string describe(std::uint32_t index, const black::AIBrain& brain)
        {
            return std::format("#{} {}", index + 1, foundry::debug::EnemyDirector::characterName(brain.Type));
        }

        // The characters the AI runs, by brain and character, so that a list made of them
        // is made again when another character takes a brain.
        std::vector<std::pair<std::uint32_t, const black::Character*>> runningBrains()
        {
            std::vector<std::pair<std::uint32_t, const black::Character*>> running;
            for (std::uint32_t index = 0; index < foundry::debug::EnemyDirector::BrainCount; index++)
            {
                if (const black::AIBrain* const brain = foundry::debug::EnemyDirector::brain(index))
                {
                    running.emplace_back(index, brain->Body.get());
                }
            }
            return running;
        }

        std::string_view missionName(std::uint8_t level) noexcept
        {
            const auto found = std::ranges::find(Missions, level, &MissionName::Level);
            return found != Missions.end() ? found->Name : std::string_view("?");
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

        bool playing(const black::FilmPlayer& player) noexcept
        {
            return player.State >= FirstPlaying && player.State <= LastPlaying;
        }

        // The film's name as the table formats it, its region's and language's parts left
        // out: "LO" for "LO_%s_%s".
        std::string filmName(std::uint32_t film)
        {
            if (film == RandomBackground)
            {
                return "(menu background)";
            }
            const black::FilmEntry* const films = black::FrontEnd::films.get();
            const char* const format = films ? films[film].NameFormat.get() : nullptr;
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
        std::vector<std::string> loadedPages(const black::FrontEnd& frontEnd)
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
                    const char* const name = entry ? entry->Name.get() : nullptr;
                    if (!name)
                    {
                        continue;
                    }
                    const std::string_view movie(name, strnlen(name, 64));
                    const bool part = std::ranges::any_of(Parts, [movie](std::string_view known)
                    {
                        return sameName(known, movie);
                    });
                    const bool listed = std::ranges::any_of(pages, [movie](const std::string& page)
                    {
                        return sameName(page, movie);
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
        void playSound(black::FrontEnd::Sound sound)
        {
            const black::SoundSystem* const system = black::SoundSystem::get();
            if (black::FrontEnd::playSound && system && system->playable())
            {
                black::FrontEnd::playSound(static_cast<std::uint32_t>(sound));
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
        ButtonSelector selector()
        {
            ButtonSelector made;
            made.Movie = ButtonSelector::Clip::Menu;
            made.Lines = Shaded;
            made.BarWidth = SelectorBar;
            return made;
        }

        Selectable selectable(std::function<void()> select, std::function<void()> focus, std::function<void()> blur)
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
            DebugScene(FrontEndPageRegistry& pages, foundry::debug::MissionTools& tools, text::NativeFont* font) :
                m_Pages(pages),
                m_Tools(tools),
                m_Font(font ? TextFont(*font) : TextFont())
            {
                setLayer(SceneLayer::Overlay);
                build();
            }

            bool back() override
            {
                playSound(black::FrontEnd::Sound::Collapse);
                close();
                return true;
            }

        protected:
            void update(const FrameTime& time, SceneInput& input) override
            {
                // A click outside the panel gives the input back to the game.
                if (const std::optional<Point> pointer = input.pointer(); interactive() && input.clicked() && pointer && !onPanel(*pointer))
                {
                    playSound(black::FrontEnd::Sound::Collapse);
                    setInteractive(false);
                    setModal(false);
                }
                if (const float opacity = interactive() ? 1.f : LeftOpacity; nodes().transform(m_Panel).Opacity != opacity)
                {
                    nodes().editTransform(m_Panel).Opacity = opacity;
                }
                m_TickPhase = std::fmod(m_TickPhase + time.Delta * TickSpacing / TickCycle, TickSpacing);
                nodes().edit<RulerTicks>(m_Ticks)->Offset = m_TickPhase;
                if (m_PendingFilm)
                {
                    if (black::FrontEndState* const state = black::FrontEndState::get())
                    {
                        state->Film = *m_PendingFilm;
                    }
                    m_PendingFilm.reset();
                }
                // Not from a row's selection, which the rows would go under.
                if (std::exchange(m_Refill, false))
                {
                    fill();
                }
                if (m_Tab == Tab::Enemies)
                {
                    m_SincePages += time.Delta;
                    if (m_SincePages >= PagesEvery)
                    {
                        m_SincePages = 0.f;
                        if (auto running = runningBrains(); running != m_ListedBrains)
                        {
                            m_ListedBrains = std::move(running);
                            fill();
                        }
                    }
                }
                if (m_Tab == Tab::Pages)
                {
                    m_SincePages += time.Delta;
                    if (m_SincePages >= PagesEvery)
                    {
                        m_SincePages = 0.f;
                        const black::FrontEnd* const frontEnd = black::FrontEnd::get();
                        if (std::vector<std::string> pages = frontEnd ? loadedPages(*frontEnd) : std::vector<std::string>(); pages != m_ListedPages)
                        {
                            m_ListedPages = std::move(pages);
                            fill();
                        }
                    }
                }
                refresh();
                scroll(input);
                m_PointerMoved = input.pointerMoved() || input.clicked();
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

            NodeID text(NodeID parent, std::string_view name, std::string value, float size, Colour tint, Point align)
            {
                NodeTree& tree = nodes();
                const NodeID node = tree.create(parent, name);
                Layout& layout = tree.editLayout(node);
                layout.Width = Length::fit();
                layout.Height = Length::fit();
                layout.Align = align;
                tree.add<Text>(node, Text{ .Value = std::move(value), .Size = size, .Tint = tint, .Align = align, .Font = m_Font });
                return node;
            }

            void setText(NodeID node, std::string_view value)
            {
                const Text* const shown = nodes().alive(node) ? nodes().get<Text>(node) : nullptr;
                if (shown && shown->Value != value)
                {
                    nodes().edit<Text>(node)->Value = value;
                }
            }

            void setTint(NodeID node, Colour tint)
            {
                const Text* const shown = nodes().alive(node) ? nodes().get<Text>(node) : nullptr;
                if (shown && shown->Tint != tint)
                {
                    nodes().edit<Text>(node)->Tint = tint;
                }
            }

            void setVisible(NodeID node, bool visible)
            {
                if (nodes().alive(node) && nodes().transform(node).Visible != visible)
                {
                    nodes().editTransform(node).Visible = visible;
                }
            }

            // A row: the menus' selector over it while focused, its label from the left and
            // its tag from the right, over the selector.
            NodeID row(NodeID parent, std::string label, std::function<Outcome()> select, std::function<std::string()> status = {})
            {
                NodeTree& tree = nodes();
                const NodeID node = tree.create(parent, "row");
                Layout& layout = tree.editLayout(node);
                layout.Height = Length::fixed(RowHeight);
                const NodeID selector = tree.create(node, "selector");
                tree.add<ButtonSelector>(selector, debug::selector());
                tree.editTransform(selector).Visible = false;
                const NodeID name = text(node, "label", std::move(label), TextSize, Ink, { 0.f, 0.5f });
                tree.editLayout(name).Margin.Left = LabelInset;
                const NodeID tag = text(node, "tag", {}, TextSize, Faint, { 1.f, 0.5f });
                tree.editLayout(tag).Margin.Right = LabelInset;
                tree.add<Selectable>(node, selectable([select = std::move(select)]
                {
                    const Outcome outcome = select();
                    if (outcome != Outcome::Sounded)
                    {
                        playSound(outcome == Outcome::Acted ? black::FrontEnd::Sound::Proceed : black::FrontEnd::Sound::Cancel);
                    }
                }, [this, selector, name]
                {
                    setVisible(selector, true);
                    setTint(name, White);
                    scrolled();
                }, [this, selector, name]
                {
                    setVisible(selector, false);
                    setTint(name, Ink);
                }));
                m_Rows.push_back({ .Selector = selector, .Label = name, .Tag = tag, .Status = std::move(status), .Shown = {} });
                return node;
            }

            void build()
            {
                NodeTree& tree = nodes();
                // The panel, on the left: the curtain, the rail and what it frames, overlaid.
                const NodeID panel = tree.create(tree.root(), "panel");
                m_Panel = panel;
                Layout& panelLayout = tree.editLayout(panel);
                panelLayout.Width = Length::fixed(PanelWidth);
                panelLayout.Margin = Edges::all(PanelMargin);
                tree.add<Fill>(tree.create(panel, "curtain"), Fill{ .Tint = Curtain });

                const NodeID rail = tree.create(panel, "rail");
                Layout& railLayout = tree.editLayout(rail);
                railLayout.Width = Length::fixed(FramePadding.Left - 2.f * RailInset);
                railLayout.Margin = { RailInset, FramePadding.Top, 0.f, FramePadding.Bottom };
                const NodeID line = tree.create(rail, "line");
                tree.editLayout(line).Width = Length::fixed(SelectorBar);
                tree.add<Fill>(line, Fill{ .Tint = Shaded });
                m_Ticks = tree.create(rail, "ticks");
                tree.add<RulerTicks>(m_Ticks, RulerTicks{ .Tint = Shaded, .Spacing = TickSpacing, .Long = 8.f, .Short = 4.f });

                const NodeID frame = tree.create(panel, "frame");
                tree.editLayout(frame).Padding = FramePadding;
                tree.add<Stack>(frame, Stack{ .Spacing = 8.f });

                const NodeID heading = tree.create(frame, "heading");
                tree.editLayout(heading).Height = Length::fit();
                text(heading, "title", "DEBUG", HeadingSize, White, { 0.f, 0.5f });
                text(heading, "keys", "F7 / ESC", TextSize, Faint, { 1.f, 0.5f });

                const NodeID status = tree.create(frame, "status");
                tree.editLayout(status).Height = Length::fit();
                tree.add<Stack>(status, Stack{ .Spacing = 2.f });
                m_GameStatus = text(status, "game", {}, TextSize, Ink, {});
                m_PageStatus = text(status, "page", {}, TextSize, Ink, {});
                m_FilmStatus = text(status, "film", {}, TextSize, Ink, {});
                m_Notice = text(status, "notice", {}, TextSize, White, {});

                const NodeID tabs = tree.create(frame, "tabs");
                Layout& tabsLayout = tree.editLayout(tabs);
                tabsLayout.Height = Length::fixed(RowHeight);
                tree.add<Stack>(tabs, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = 6.f });
                for (const auto& [of, label] : { std::pair{ Tab::Missions, "MISSIONS" }, std::pair{ Tab::Player, "PLAYER" }, std::pair{ Tab::Enemies, "ENEMIES" }, std::pair{ Tab::Films, "FILMS" }, std::pair{ Tab::Pages, "PAGES" } })
                {
                    const NodeID node = tree.create(tabs, label);
                    tree.editLayout(node).Width = Length::fixed(TabWidth);
                    const NodeID selector = tree.create(node, "selector");
                    tree.add<ButtonSelector>(selector, debug::selector());
                    tree.editTransform(selector).Visible = false;
                    const NodeID name = text(node, "label", label, TextSize, Ink, { 0.5f, 0.5f });
                    const NodeID underline = tree.create(node, "underline");
                    Layout& underlineLayout = tree.editLayout(underline);
                    underlineLayout.Height = Length::fixed(Underline);
                    underlineLayout.Align = { 0.f, 1.f };
                    tree.add<Fill>(underline, Fill{ .Tint = Shaded });
                    tree.add<Selectable>(node, selectable([this, of]
                    {
                        playSound(black::FrontEnd::Sound::Map);
                        show(of);
                    }, [this, selector]
                    {
                        setVisible(selector, true);
                        scrolled();
                    }, [this, selector]
                    {
                        setVisible(selector, false);
                    }));
                    m_Tabs.push_back({ of, node, selector, name, underline });
                }

                const NodeID rule = tree.create(frame, "rule");
                tree.editLayout(rule).Height = Length::fixed(1.f);
                tree.add<Fill>(rule, Fill{ .Tint = Faint });

                // What shows of the list, and the list, which scrolls up in it.
                m_View = tree.create(frame, "view");
                m_List = tree.create(m_View, "list");
                tree.editLayout(m_List).Height = Length::fit();
                tree.add<Stack>(m_List, Stack{});
                show(Tab::Missions);
            }

            void show(Tab tab)
            {
                m_Tab = tab;
                m_SincePages = PagesEvery;
                for (const TabButton& button : m_Tabs)
                {
                    const bool shown = button.Of == tab;
                    setTint(button.Label, shown ? White : Ink);
                    setVisible(button.Underline, shown);
                }
                m_Quiet = true;
                fill();
                const auto selected = std::ranges::find(m_Tabs, tab, &TabButton::Of);
                if (selected != m_Tabs.end())
                {
                    focus(selected->Node);
                }
                m_Quiet = false;
            }

            // SNDChange, as the focus moves, but not where the overlay moves it itself.
            void scrolled()
            {
                if (!m_Quiet)
                {
                    playSound(black::FrontEnd::Sound::Scroll);
                }
            }

            // The list's rows, as the tab has them.
            void fill()
            {
                NodeTree& tree = nodes();
                // The focus off the rows that go, onto the tab, quietly.
                if (const NodeID focused = this->focused(); focused && tree.parent(focused) == m_List)
                {
                    const bool quiet = m_Quiet;
                    m_Quiet = true;
                    const auto selected = std::ranges::find(m_Tabs, m_Tab, &TabButton::Of);
                    focus(selected != m_Tabs.end() ? selected->Node : NodeID{});
                    m_Quiet = quiet;
                }
                while (const NodeID child = tree.firstChild(m_List))
                {
                    tree.destroy(child);
                }
                m_Rows.clear();
                m_Scroll = 0.f;
                switch (m_Tab)
                {
                case Tab::Missions:
                    fillMissions();
                    break;
                case Tab::Player:
                    fillPlayer();
                    break;
                case Tab::Enemies:
                    fillEnemies();
                    break;
                case Tab::Films:
                    fillFilms();
                    break;
                case Tab::Pages:
                    fillPages();
                    break;
                }
            }

            void fillMissions()
            {
                row(m_List, "DIFFICULTY", []
                {
                    black::Game* const game = black::Game::get();
                    if (!game)
                    {
                        return Outcome::Refused;
                    }
                    game->Difficulty = (game->Difficulty + 1) % Difficulties.size();
                    return Outcome::Acted;
                }, []
                {
                    const black::Game* const game = black::Game::get();
                    return game && game->Difficulty < Difficulties.size() ? std::string(Difficulties[game->Difficulty]) : std::string();
                });
                // In the campaign's order, as the game's mission selector lists them.
                const std::uint8_t* const order = black::Mission::levels.get();
                for (std::size_t index = 0; index < black::Mission::Count; index++)
                {
                    const std::uint8_t level = order ? order[index] : Missions[index].Level;
                    row(m_List, std::format("{}  {}", index + 1, missionName(level)), [this, level]
                    {
                        return startMission(level);
                    }, [level]
                    {
                        const black::Game* const game = black::Game::get();
                        return std::string(game && game->inMission() && game->Level == level ? "PLAYING" : "");
                    });
                }
            }

            // Starts the mission at level from its first stage, as the mission selector and
            // the pause menu's RESTART do: from the front end through the level's opening
            // film, in a mission at once. The overlay closes, so the game takes its input.
            Outcome startMission(std::uint8_t level)
            {
                black::Game* const game = black::Game::get();
                const black::FrontEnd* const frontEnd = black::FrontEnd::get();
                if (!game || !frontEnd || !frontEnd->Ready)
                {
                    m_NoticeText = "not now: the game is between states";
                    return Outcome::Refused;
                }
                if (*black::Input::map == 0)
                {
                    m_NoticeText = "press start first";
                    return Outcome::Refused;
                }
                const bool fromFrontEnd = game->inFrontEnd();
                if (fromFrontEnd && (frontEnd->PageState != black::FrontEnd::RunningPage || frontEnd->Requested == 1 || frontEnd->Leaving != 0))
                {
                    m_NoticeText = "not now: the front end is changing pages";
                    return Outcome::Refused;
                }
                if (!fromFrontEnd && !game->inMission())
                {
                    m_NoticeText = "not now: the game is loading";
                    return Outcome::Refused;
                }
                game->Level = level;
                game->Stage = 1;
                game->NewMission = 1;
                Logger::info("ui: debug: mission {} ({}) from {}", level, missionName(level), fromFrontEnd ? "front end" : "mission");
                close();
                // Before the game changes state under it.
                playSound(black::FrontEnd::Sound::Proceed);
                if (fromFrontEnd)
                {
                    black::Mission::startNew(GPointer<const char>());
                }
                else
                {
                    black::Mission::restart(GPointer<const char>());
                }
                return Outcome::Sounded;
            }

            // Gives the input back to the game, the overlay left shown, as a click outside it
            // does: so that the camera flies, or looks around with what it carries.
            void leave()
            {
                setInteractive(false);
                setModal(false);
            }

            void fillPlayer()
            {
                foundry::debug::FreeCamera& camera = m_Tools.camera();
                foundry::debug::PlayerDirector& player = m_Tools.player();
                row(m_List, "FREE CAMERA", [this, &camera]
                {
                    if (camera.flying())
                    {
                        camera.setFlying(false);
                        return Outcome::Acted;
                    }
                    if (!camera.setFlying(true))
                    {
                        m_NoticeText = "not now: no mission camera";
                        return Outcome::Refused;
                    }
                    m_NoticeText = "flying: mouse, WASD, SPACE / CTRL, SHIFT faster; F7 for the overlay";
                    leave();
                    return Outcome::Acted;
                }, [&camera]
                {
                    return camera.available() || camera.flying() ? onOff(camera.flying()) : std::string("-");
                });
                row(m_List, "CAMERA SPEED", [&camera]
                {
                    const auto next = std::ranges::upper_bound(CameraSpeeds, camera.speed());
                    camera.setSpeed(next != CameraSpeeds.end() ? *next : CameraSpeeds.front());
                    return Outcome::Acted;
                }, [&camera]
                {
                    return std::format("{:g} M/S", camera.speed());
                });
                row(m_List, "MOVE TO CAMERA", [this, &player]
                {
                    if (!player.moveToCamera())
                    {
                        m_NoticeText = "not now: no player or camera";
                        return Outcome::Refused;
                    }
                    return Outcome::Acted;
                });
                row(m_List, "INVULNERABLE", [&player]
                {
                    player.setInvulnerable(!player.invulnerable());
                    return Outcome::Acted;
                }, [&player]
                {
                    return onOff(player.invulnerable());
                });
                row(m_List, "ENDLESS AMMO", [&player]
                {
                    player.setEndlessAmmo(!player.endlessAmmo());
                    return Outcome::Acted;
                }, [&player]
                {
                    return onOff(player.endlessAmmo());
                });
                row(m_List, "HEAL", [&player]
                {
                    return player.heal() ? Outcome::Acted : Outcome::Refused;
                }, [&player]
                {
                    const black::Character* const character = foundry::debug::PlayerDirector::player();
                    return character ? std::format("{:.0f} / {:.0f}", character->Health, player.mostHealth()) : std::string("-");
                });
            }

            void fillEnemies()
            {
                foundry::debug::EnemyDirector& enemies = m_Tools.enemies();
                if (m_Chosen && !foundry::debug::EnemyDirector::brain(*m_Chosen))
                {
                    m_Chosen.reset();
                }
                if (m_Chosen)
                {
                    fillCharacter(*m_Chosen);
                    return;
                }
                row(m_List, "FREEZE ALL", [&enemies]
                {
                    enemies.setFrozenAll(!enemies.frozenAll());
                    return Outcome::Acted;
                }, [&enemies]
                {
                    return onOff(enemies.frozenAll());
                });
                row(m_List, "AI IGNORES ME", [&enemies]
                {
                    enemies.setIgnoringPlayer(!enemies.ignoringPlayer());
                    return Outcome::Acted;
                }, [&enemies]
                {
                    return onOff(enemies.ignoringPlayer());
                });
                row(m_List, "REMOVE ALL ENEMIES", [this, &enemies]
                {
                    const std::uint32_t removed = enemies.removeEnemies();
                    m_NoticeText = std::format("removed {}", removed);
                    return removed != 0 ? Outcome::Acted : Outcome::Refused;
                });
                for (const auto& [index, body] : m_ListedBrains)
                {
                    const black::AIBrain* const brain = foundry::debug::EnemyDirector::brain(index);
                    if (!brain)
                    {
                        continue;
                    }
                    row(m_List, describe(index, *brain), [this, index]
                    {
                        if (!foundry::debug::EnemyDirector::brain(index))
                        {
                            return Outcome::Refused;
                        }
                        m_Chosen = index;
                        m_Refill = true;
                        return Outcome::Acted;
                    }, [this, index]
                    {
                        return characterStatus(index);
                    });
                }
            }

            // A character's health, how it fires and what was set for it.
            std::string characterStatus(std::uint32_t index) const
            {
                const black::AIBrain* const brain = foundry::debug::EnemyDirector::brain(index);
                if (!brain)
                {
                    return "GONE";
                }
                const foundry::debug::EnemyDirector& enemies = m_Tools.enemies();
                std::string status = brain->Body->LifeState == black::Character::Alive ? std::format("{:.0f} HP  {}", brain->Body->Health, foundry::debug::EnemyDirector::firing(*brain)) : std::string("DOWN");
                if (enemies.frozen(index))
                {
                    status += "  FROZEN";
                }
                if (enemies.carried() == index)
                {
                    status += "  CARRIED";
                }
                return status;
            }

            std::string targetName(std::int32_t target) const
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
                const black::AIBrain* const brain = target >= 0 ? EnemyDirector::brain(static_cast<std::uint32_t>(target)) : nullptr;
                return brain ? describe(static_cast<std::uint32_t>(target), *brain) : std::string("NOBODY");
            }

            // The rows for one character the AI runs, by its brain's index.
            void fillCharacter(std::uint32_t index)
            {
                using foundry::debug::EnemyDirector;
                EnemyDirector& enemies = m_Tools.enemies();
                const black::AIBrain* const chosen = EnemyDirector::brain(index);
                row(m_List, std::format("< {}", describe(index, *chosen)), [this]
                {
                    m_Chosen.reset();
                    m_Refill = true;
                    return Outcome::Acted;
                }, [this, index]
                {
                    return characterStatus(index);
                });
                row(m_List, "TARGETS", []
                {
                    return Outcome::Refused;
                }, [this, index]
                {
                    const black::AIBrain* const brain = EnemyDirector::brain(index);
                    return brain ? targetName(EnemyDirector::target(*brain)) : std::string();
                });
                row(m_List, "FREEZE", [&enemies, index]
                {
                    return enemies.setFrozen(index, !enemies.frozen(index)) ? Outcome::Acted : Outcome::Refused;
                }, [&enemies, index]
                {
                    return onOff(enemies.frozen(index));
                });
                row(m_List, "CARRY", [this, &enemies, index]
                {
                    if (enemies.carried() == index)
                    {
                        enemies.setCarried(std::nullopt);
                        return Outcome::Acted;
                    }
                    if (!enemies.setCarried(index))
                    {
                        return Outcome::Refused;
                    }
                    m_NoticeText = "carrying: look around to move it; F7 for the overlay";
                    leave();
                    return Outcome::Acted;
                }, [&enemies, index]
                {
                    return onOff(enemies.carried() == index);
                });
                row(m_List, "BRING HERE", [&enemies, index]
                {
                    return enemies.bring(index) ? Outcome::Acted : Outcome::Refused;
                });
                row(m_List, "GO TO", [&enemies, index]
                {
                    return enemies.visit(index) ? Outcome::Acted : Outcome::Refused;
                });
                row(m_List, "HEAL", [&enemies, index]
                {
                    return enemies.heal(index) ? Outcome::Acted : Outcome::Refused;
                });
                // Its own choice, the player, then each other character, in turn.
                row(m_List, "SET TARGET", [this, &enemies, index]
                {
                    std::vector<std::int32_t> choices = { EnemyDirector::NoTarget, EnemyDirector::PlayerTarget };
                    for (const auto& [other, body] : runningBrains())
                    {
                        if (other != index)
                        {
                            choices.push_back(static_cast<std::int32_t>(other));
                        }
                    }
                    const auto current = std::ranges::find(choices, enemies.forcedTarget(index));
                    const std::int32_t next = current != choices.end() && current + 1 != choices.end() ? *(current + 1) : choices.front();
                    if (!enemies.setTarget(index, next))
                    {
                        m_NoticeText = "target not taken yet";
                        return Outcome::Refused;
                    }
                    return Outcome::Acted;
                }, [this, &enemies, index]
                {
                    const std::int32_t forced = enemies.forcedTarget(index);
                    return forced == EnemyDirector::NoTarget ? std::string("ITS OWN CHOICE") : targetName(forced);
                });
                row(m_List, "REMOVE", [this, &enemies, index]
                {
                    if (!enemies.remove(index))
                    {
                        return Outcome::Refused;
                    }
                    m_Chosen.reset();
                    m_Refill = true;
                    return Outcome::Acted;
                });
                const black::WeaponDatabase* const database = black::WeaponDatabase::current ? black::WeaponDatabase::get() : nullptr;
                const std::uint32_t weapons = database && database->Table ? database->Table->Count : 0;
                for (std::uint32_t weapon = 0; weapon < weapons; weapon++)
                {
                    row(m_List, std::format("WEAPON  {}", weaponName(weapon)), [this, &enemies, index, weapon]
                    {
                        if (!enemies.arm(index, weapon))
                        {
                            m_NoticeText = std::format("{} is not loaded in this level", weaponName(weapon));
                            return Outcome::Refused;
                        }
                        return Outcome::Acted;
                    }, [index, weapon]
                    {
                        const black::AIBrain* const brain = EnemyDirector::brain(index);
                        const black::WeaponInstance* const held = brain ? brain->Body->Weapon.get() : nullptr;
                        return std::string(held && held->ID == weapon ? "HELD" : "");
                    });
                }
            }

            void fillFilms()
            {
                row(m_List, "STOP", [this]
                {
                    black::FrontEndState* const state = filmState();
                    if (!state)
                    {
                        return Outcome::Refused;
                    }
                    state->Film = 0;
                    return Outcome::Acted;
                });
                row(m_List, "SKIP", [this]
                {
                    black::FrontEndState* const state = filmState();
                    if (!state || !playing(state->Films))
                    {
                        return Outcome::Refused;
                    }
                    state->Films.Skip = 1;
                    return Outcome::Acted;
                });
                row(m_List, "RESTART", [this]
                {
                    black::FrontEndState* const state = filmState();
                    if (!state || state->StartedFilm == 0)
                    {
                        return Outcome::Refused;
                    }
                    play(*state, state->StartedFilm);
                    return Outcome::Acted;
                });
                row(m_List, "LOOP", [this]
                {
                    black::FrontEndState* const state = filmState();
                    if (!state)
                    {
                        return Outcome::Refused;
                    }
                    state->LoopFilm = state->LoopFilm ? 0 : 1;
                    return Outcome::Acted;
                }, []
                {
                    const black::FrontEndState* const state = black::FrontEndState::get();
                    return state ? std::string(state->LoopFilm ? "ON" : "OFF") : std::string();
                });
                for (std::uint32_t film = 1; film < black::FrontEnd::FilmCount; film++)
                {
                    row(m_List, std::format("{:02}  {}", film, filmName(film)), [this, film]
                    {
                        black::FrontEndState* const state = filmState();
                        if (!state)
                        {
                            return Outcome::Refused;
                        }
                        play(*state, film);
                        return Outcome::Acted;
                    }, [film]
                    {
                        const black::FrontEndState* const state = black::FrontEndState::get();
                        if (state && state->StartedFilm == film && playing(state->Films))
                        {
                            return std::string("PLAYING");
                        }
                        const black::FilmEntry* const films = black::FrontEnd::films.get();
                        return std::string(films && films[film].Background ? "BACKGROUND" : "");
                    });
                }
            }

            void fillPages()
            {
                row(m_List, "NATIVE PAGES", [this]
                {
                    m_Pages.setBypassed(!m_Pages.bypassed());
                    return Outcome::Acted;
                }, [this]
                {
                    return std::string(m_Pages.bypassed() ? "OFF" : "ON");
                });
                for (const std::string& page : m_ListedPages)
                {
                    row(m_List, page, [page]
                    {
                        black::FrontEnd* const frontEnd = black::FrontEnd::get();
                        return frontEnd && frontEnd->Ready && frontEnd->open(page) ? Outcome::Acted : Outcome::Refused;
                    }, [this, page]
                    {
                        const black::FrontEnd* const frontEnd = black::FrontEnd::get();
                        if (frontEnd && sameName(frontEnd->page(), page))
                        {
                            return std::string("SHOWN");
                        }
                        return std::string(m_Pages.replaced(page) ? "NATIVE" : "");
                    });
                }
            }

            // The front end's state while the front end runs, which plays the films; none in
            // a mission.
            static black::FrontEndState* filmState() noexcept
            {
                return black::FrontEnd::get() ? black::FrontEndState::get() : nullptr;
            }

            // Starts film; where it is the one started, stops it first, for a frame, so that
            // the update starts it again.
            void play(black::FrontEndState& state, std::uint32_t film)
            {
                if (state.StartedFilm == film)
                {
                    state.Film = 0;
                    m_PendingFilm = film;
                }
                else
                {
                    state.Film = film;
                }
            }

            // The status lines and the rows' tags as they are now.
            void refresh()
            {
                const black::Game* const game = black::Game::get();
                if (!game)
                {
                    setText(m_GameStatus, "GAME  -");
                }
                else if (game->inMission())
                {
                    setText(m_GameStatus, std::format("GAME  MISSION  {} (level {}, stage {})  {}", missionName(game->Level), game->Level, game->Stage, game->Difficulty < Difficulties.size() ? Difficulties[game->Difficulty] : "?"));
                }
                else
                {
                    setText(m_GameStatus, game->inFrontEnd() ? "GAME  FRONT END" : "GAME  LOADING");
                }
                setText(m_Notice, m_NoticeText);
                const black::FrontEnd* const frontEnd = black::FrontEnd::get();
                if (!frontEnd)
                {
                    setText(m_PageStatus, "PAGE  (front end not running)");
                }
                else
                {
                    const std::string_view page = frontEnd->page();
                    const std::string_view requested = frontEnd->requested();
                    std::string line = std::format("PAGE  {}  {}", page.empty() ? "-" : page, m_Pages.replaced(page) && !m_Pages.bypassed() ? "NATIVE" : "MOVIE");
                    if (!requested.empty())
                    {
                        line += std::format("  > {}", requested);
                    }
                    setText(m_PageStatus, line);
                }
                const black::FrontEndState* const state = frontEnd ? black::FrontEndState::get() : nullptr;
                if (!state)
                {
                    setText(m_FilmStatus, "FILM  -");
                }
                else
                {
                    const black::FilmPlayer& player = state->Films;
                    const std::string_view name(player.Name, strnlen(player.Name, sizeof(player.Name)));
                    setText(m_FilmStatus, playing(player) ? std::format("FILM  {:02} {}  STATE {:#04x}", state->StartedFilm, name, player.State) : std::string("FILM  stopped"));
                }
                for (Row& shown : m_Rows)
                {
                    if (!shown.Status)
                    {
                        continue;
                    }
                    if (std::string status = shown.Status(); status != shown.Shown)
                    {
                        setText(shown.Tag, status);
                        shown.Shown = std::move(status);
                    }
                }
            }

            // Whether point, in canvas units, falls on the panel as it is drawn.
            bool onPanel(Point point) const
            {
                const NodeTree& tree = nodes();
                Affine inverse;
                if (!tree.world(m_Panel).invert(inverse))
                {
                    return false;
                }
                const Point local = inverse.apply(point);
                const Point size = tree.slot(m_Panel).size();
                return local.X >= 0.f && local.Y >= 0.f && local.X <= size.X && local.Y <= size.Y;
            }

            // The wheel scrolls the list; the keys scroll it to the focus.
            void scroll(const SceneInput& input)
            {
                NodeTree& tree = nodes();
                const Rect& view = tree.slot(m_View);
                const float most = std::max(tree.slot(m_List).Height - view.Height, 0.f);
                if (input.wheel() != 0 && input.pointer())
                {
                    m_Scroll -= static_cast<float>(input.wheel()) * WheelRows * RowHeight;
                }
                const NodeID focused = this->focused();
                if (focused != m_Focused && !m_PointerMoved && focused && tree.parent(focused) == m_List)
                {
                    const Rect& at = tree.slot(focused);
                    if (at.Y < m_Scroll)
                    {
                        m_Scroll = at.Y;
                    }
                    else if (at.Y + at.Height > m_Scroll + view.Height)
                    {
                        m_Scroll = at.Y + at.Height - view.Height;
                    }
                }
                m_Focused = focused;
                m_Scroll = std::clamp(m_Scroll, 0.f, most);
                const Point scrolled = { 0.f, -m_Scroll };
                if (tree.transform(m_List).Translation != scrolled)
                {
                    tree.editTransform(m_List).Translation = scrolled;
                }
                const std::optional<Rect> clip = Rect{ 0.f, 0.f, view.Width, view.Height };
                if (tree.transform(m_View).Clip != clip)
                {
                    tree.editTransform(m_View).Clip = clip;
                }
            }

            FrontEndPageRegistry& m_Pages;
            foundry::debug::MissionTools& m_Tools;
            TextFont m_Font;
            Tab m_Tab = Tab::Missions;
            std::vector<TabButton> m_Tabs;
            std::vector<Row> m_Rows;
            NodeID m_Panel;
            NodeID m_Ticks;
            float m_TickPhase = 0.f;
            NodeID m_GameStatus;
            NodeID m_PageStatus;
            NodeID m_FilmStatus;
            NodeID m_Notice;
            std::string m_NoticeText;
            NodeID m_View;
            NodeID m_List;
            float m_Scroll = 0.f;
            NodeID m_Focused;
            bool m_PointerMoved = false;
            std::vector<std::string> m_ListedPages;
            std::vector<std::pair<std::uint32_t, const black::Character*>> m_ListedBrains;
            // The character the ENEMIES tab shows, by its brain's index.
            std::optional<std::uint32_t> m_Chosen;
            // The rows are to be made again at the next update.
            bool m_Refill = false;
            float m_SincePages = 0.f;
            std::optional<std::uint32_t> m_PendingFilm;
            // While the overlay moves the focus itself, which sounds nothing.
            bool m_Quiet = false;
        };
    }

    DebugOverlay::DebugOverlay(FrameEnd& frameEnd, scene::SceneManager& scenes, FrontEndPageRegistry& pages, foundry::debug::MissionTools& tools, runner::Input* input, text::NativeFont* font) :
        m_Scenes(scenes),
        m_Pages(pages),
        m_Tools(tools),
        m_Input(input),
        m_Font(font)
    {
        frameEnd.add("the debug overlay", [this]
        {
            frame();
        });
    }

    DebugOverlay::~DebugOverlay()
    {
        if (open())
        {
            m_Scenes.remove(*m_Shown);
        }
    }

    bool DebugOverlay::open() const noexcept
    {
        return m_Shown && m_Scenes.contains(m_Shown);
    }

    void DebugOverlay::frame()
    {
        // Closed by Back: forgotten at once, before another scene can be made where it was.
        if (m_Shown && !m_Scenes.contains(m_Shown))
        {
            m_Shown = nullptr;
        }
        if (!m_Input)
        {
            return;
        }
        const bool held = m_Input->keyHeld(input::keys::F7);
        const bool pressed = held && !m_Held;
        m_Held = held;
        if (!pressed)
        {
            return;
        }
        if (open() && !m_Shown->interactive())
        {
            // Shown but left: focused again.
            playSound(black::FrontEnd::Sound::Expand);
            m_Shown->setInteractive(true);
            m_Shown->setModal(true);
            return;
        }
        if (open())
        {
            playSound(black::FrontEnd::Sound::Collapse);
            m_Scenes.remove(*m_Shown);
            m_Shown = nullptr;
            Logger::info("ui: debug overlay closed");
            return;
        }
        m_Shown = &m_Scenes.push<DebugScene>(m_Pages, m_Tools, m_Font);
        playSound(black::FrontEnd::Sound::Expand);
        Logger::info("ui: debug overlay open");
    }
}
