#include <foundry/ui/debug/DebugOverlay.hpp>
#include <foundry/ui/debug/PerformanceView.hpp>
#include <foundry/ui/debug/PhysicsView.hpp>

#include <foundry/black/AI.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/debug/MissionTools.hpp>
#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/input/dualsense/TriggerProfile.hpp>
#include <foundry/text/NativeFont.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/FrontEndPageRegistry.hpp>
#include <foundry/ui/options/OptionNavigator.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/SceneManager.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/RulerTicks.hpp>
#include <foundry/ui/scene/components/Selectable.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>

#include <bjit/Magnum.hpp>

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

        /// Size of the focused panel's design canvas.
        constexpr Point FullCanvas = { 1280.f, 720.f };
        /// Canvas for the non-interactive overlay beside gameplay.
        constexpr Point CompactCanvas = { 1920.f, 1080.f };
        /// Width of the compact menu panel on a 1080-line canvas.
        constexpr float PanelWidth = 560.f;
        constexpr float PanelMargin = 10.f; ///< Distance from the outer edges of the canvas.
        constexpr float RailInset = 10.f;   ///< Offset from the panel edge to the ruler.
        /// Insets around the panel contents.
        constexpr Edges FramePadding = { 34.f, 18.f, 18.f, 18.f };
        constexpr float RowHeight = 30.f;   ///< Height of a selectable entry in canvas units.
        constexpr float HeadingSize = 22.f; ///< Font size for the panel title.
        constexpr float TextSize = 16.f;    ///< Font size for labels and status values.
        constexpr float LabelInset = 10.f;  ///< Horizontal inset of a row's label and tag.
        constexpr float SelectorBar = 2.f;  ///< Width of the focus selector's end bars.
        constexpr float Underline = 2.f;    ///< Thickness of the active tab indicator.
        /// Rows a notch of the wheel scrolls.
        constexpr float WheelRows = 3.f;
        /// How often the pages loaded and the characters the AI runs are listed again, in seconds.
        constexpr float PagesEvery = 0.5f;
        /// The free camera's speeds, in metres a second, which its row steps through.
        constexpr std::array<float, 6> CameraSpeeds = { 2.f, 4.f, 8.f, 16.f, 32.f, 64.f };
        /// Distance between long ruler ticks.
        constexpr float TickSpacing = 12.f;
        /// Seconds per tick spacing.
        ///
        /// @note The menus' Rolling number& bar moves down one spacing every 20 frames at 30 Hz.
        constexpr float TickCycle = 20.f / 30.f;
        /// The panel's opacity while the game has the input.
        constexpr float LeftOpacity = 0.55f;

        /// Background based on the front end's dark curtains.
        constexpr Colour Curtain = RGBA(9, 16, 16, 0xEA);
        /// Unfocused text matching the front end's rows.
        constexpr Colour Ink = RGBA(0xA0, 0xC5, 0xAF, 0xFF);
        /// Muted colour for secondary information.
        constexpr Colour Faint = RGBA(0x8C, 0xB5, 0x9B, 0xDA);
        /// Highlighted caption colour.
        constexpr Colour White = { 1.f, 1.f, 1.f, 1.f };
        /// Half-intensity ink used for the selector.
        constexpr Colour Shaded = { 0.5f, 0.5f, 0.5f, 1.f };

        /// The film that is a random menu background, which has no name of its own.
        constexpr std::uint32_t RandomBackground = 2;

        /// Display name associated with a game level.
        ///
        /// @note Names follow Blackout Legacy's debug panel. BLACK's mission selector determines campaign order
        ///       through black::Mission.
        struct MissionEntry
        {
            std::uint8_t Level;    ///< Level ID, independent of its position in the campaign.
            std::string_view Name; ///< Mission caption for the debug panel.
        };

        /// Known campaign captions indexed by lookup of the level ID.
        constexpr std::array<MissionEntry, 8> MissionNames = { { { 0, "Veblensk City Streets" }, { 1, "Treneska Border Crossing" }, { 3, "Naszran Foundry" }, { 4, "Tivliz Asylum" }, { 5, "Naszran Town" }, { 6, "Vratska Dockyard" }, { 7, "Graznei Bridge" }, { 8, "Spetriniv Gulag" } } };

        /// Display names in game difficulty order.
        constexpr std::array<std::string_view, 4> Difficulties = { "EASY", "NORMAL", "HARD", "BLACK OPS" };

        /// Formats a boolean for a row's tag.
        ///
        /// @param on Current toggle state.
        /// @return ON when set and OFF otherwise.
        std::string OnOff(bool on)
        {
            return on ? "ON" : "OFF";
        }

        /// Formats the game's inventory entry for a character row.
        ///
        /// @param id Game inventory index.
        /// @return Known label or a numbered fallback.
        std::string WeaponName(std::uint32_t id)
        {
            return id < input::WeaponCount ? std::string(input::Weapons[id].Label) : std::format("WEAPON {}", id);
        }

        /// Formats a character for display.
        ///
        /// @param index Zero-based AI brain slot.
        /// @param brain Live game state for the chosen character.
        /// @return One-based slot number followed by the character type.
        std::string Describe(std::uint32_t index, const black::AIBrain& brain)
        {
            return std::format("#{} {}", index + 1, foundry::debug::EnemyDirector::CharacterName(brain.Type));
        }

        /// Takes a snapshot for detecting newly assigned characters.
        ///
        /// @return Live brain indices paired with borrowed body identities in index order.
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

        /// Looks up a campaign caption.
        ///
        /// @param level Game level identifier.
        /// @return Static name or a question mark for an unknown level.
        std::string_view MissionName(std::uint8_t level) noexcept
        {
            const auto found = std::ranges::find(MissionNames, level, &MissionEntry::Level);
            return found != MissionNames.end() ? found->Name : std::string_view("?");
        }

        /// Formats a title from the film table without region and language placeholders.
        ///
        /// @param film Valid film table index or the random background entry.
        /// @return Short name such as LO for LO_%s_%s, a menu background label for the random entry or a question
        ///         mark without a format.
        std::string FilmName(std::uint32_t film)
        {
            if (film == RandomBackground)
            {
                return "(menu background)";
            }
            const black::FilmEntry* const entries = black::FrontEnd::Films.Get();
            const char* const format = entries ? entries[film].NameFormat.Get() : nullptr;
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

        /// Requests a menu sound when the sound system is playable.
        ///
        /// @param sound Front end sound ID.
        void PlaySound(black::FrontEnd::Sound sound)
        {
            const black::SoundSystem* const system = black::SoundSystem::Get();
            if (black::FrontEnd::PlaySound && system && system->IsPlayable())
            {
                black::FrontEnd::PlaySound(static_cast<std::uint32_t>(sound));
            }
        }

        /// Feedback policy after a row selection, using SNDSelect for success or SNDError on refusal unless the
        /// row supplied its own sound.
        enum class Outcome : std::uint8_t
        {
            /// Play the selection sound.
            Acted,
            /// Play the error sound.
            Refused,
            Sounded ///< Skip feedback because the action supplied its own.
        };

        /// Configures the open selector for an overlay row.
        ///
        /// @return A menu selector spanning its slot.
        ButtonSelector GetSelector()
        {
            ButtonSelector made;
            made.Movie = ButtonSelector::Clip::Menu;
            made.Lines = Shaded;
            made.BarWidth = SelectorBar;
            return made;
        }

        /// Builds the callbacks for a row or tab.
        ///
        /// @param select Action on activation.
        /// @param focus Action when focused.
        /// @param blur Action when focus leaves.
        /// @return Enabled focus target with automatic direction links.
        Selectable MakeSelectable(std::function<void()> select, std::function<void()> focus, std::function<void()> blur)
        {
            Selectable made;
            made.OnSelect = std::move(select);
            made.OnFocus = std::move(focus);
            made.OnBlur = std::move(blur);
            return made;
        }

        /// A modal debug panel that continues refreshing when the game regains input.
        class DebugScene final : public Scene
        {
        public:
            /// Creates the tabs and initial mission list above the game.
            ///
            /// @param registry Page replacement service to inspect and bypass.
            /// @param missionTools Runtime services used by the mission tabs.
            /// @param nativeFont Optional borrowed face, null for the game's font.
            DebugScene(FrontEndPageRegistry& registry, foundry::debug::MissionTools& missionTools, text::NativeFont* nativeFont) :
                pages(registry),
                tools(missionTools),
                settings(GetRuntime().GetOptions()),
                font(nativeFont ? TextFont(*nativeFont) : TextFont())
            {
                SetLayer(SceneLayer::Overlay);
                Build();
            }

            /// Closes the panel with the collapse sound.
            ///
            /// @return True to consume Back.
            bool Back() override
            {
                if (tab == Tab::CPU && showingHooks)
                {
                    showingHooks = false;
                    refill = true;
                    PlaySound(black::FrontEnd::Sound::Collapse);
                    return true;
                }
                if (tab == Tab::Settings && settings.Back())
                {
                    refill = true;
                    PlaySound(black::FrontEnd::Sound::Collapse);
                    return true;
                }
                PlaySound(black::FrontEnd::Sound::Collapse);
                Close();
                return true;
            }

        protected:
            /// Refreshes state, handles scrolling and releases focus on an outside click.
            ///
            /// @param time Elapsed time for the ruler and periodic list refresh.
            /// @param input Pointer and navigation state remaining for this panel.
            void Update(const FrameTime& time, SceneInput& input) override
            {
                if (tab == Tab::Settings)
                {
                    UpdateSettings(input);
                }
                // A click outside the panel gives the input back to the game.
                if (const std::optional<Point> pointer = input.GetPointer(); IsInteractive() && input.IsClicked() && pointer && !OnPanel(*pointer))
                {
                    PlaySound(black::FrontEnd::Sound::Collapse);
                    Leave();
                    input.ConsumeAll();
                }
                if (const float opacity = IsInteractive() ? 1.f : LeftOpacity; GetNodes().GetTransform(panel).Opacity != opacity)
                {
                    GetNodes().EditTransform(panel).Opacity = opacity;
                    GetNodes().Edit<CanvasScaler>(GetNodes().GetRoot())->Reference = IsInteractive() ? FullCanvas : CompactCanvas;
                    GetNodes().EditLayout(panel).Width = IsInteractive() ? Length::Fill() : Length::Fixed(PanelWidth);
                }
                tickPhase = std::fmod(tickPhase + time.Delta * TickSpacing / TickCycle, TickSpacing);
                GetNodes().Edit<RulerTicks>(ticks)->Offset = tickPhase;
                // Not from a row's selection, which the rows would go under.
                if (tab == Tab::CPU && modRevision != GetRuntime().GetMods().GetRevision())
                {
                    refill = true;
                }
                if (std::exchange(refill, false))
                {
                    FillList();
                    if ((tab == Tab::Settings || tab == Tab::CPU) && !rows.empty())
                    {
                        quiet = true;
                        Focus(GetNodes().Parent(rows.front().Label));
                        quiet = false;
                    }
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
                        if (std::vector<std::string> loaded = frontEnd ? frontEnd->GetLoadedPages() : std::vector<std::string>(); loaded != listedPages)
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
            /// Active source of rows in the debug panel.
            enum class Tab : std::uint8_t
            {
                /// Campaign and difficulty controls.
                Missions,
                /// Player state and camera settings.
                Player,
                /// Running AI characters and their details.
                Enemies,
                /// Playback controls for front end media.
                Films,
                Physics,  ///< Body motion, contacts and ragdolls.
                System,   ///< Process, thread and heap counters.
                CPU,      ///< Independent instruction controls.
                Settings, ///< Runtime and mod options.
                Pages     ///< Loaded movies and native replacement settings.
            };

            /// Live handles and cached status of one selectable list entry.
            struct Row
            {
                NodeID Selector; ///< Row highlight visible during focus.
                NodeID Label;    ///< Left-aligned caption.
                NodeID Tag;      ///< Right-aligned status text.
                /// What the tag says now, asked again each frame.
                std::function<std::string()> Status;
                std::string Shown; ///< Last status written to the tag.
            };

            /// Nodes representing one category in the tab strip.
            struct TabButton
            {
                Tab Of;           ///< Category selected on activation.
                NodeID Node;      ///< Focusable root of this tab.
                NodeID Selector;  ///< Highlight behind the tab caption.
                NodeID Label;     ///< Category caption.
                NodeID Underline; ///< Indicator for the current category.
            };

            /// Adds a fitted label using the panel font.
            ///
            /// @param parent Container for the label.
            /// @param name Local child name.
            /// @param value Initial UTF-8 content.
            /// @param size Font size in canvas units.
            /// @param tint Initial colour.
            /// @param align Alignment of the slot and text.
            /// @return New text node.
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

            /// Updates a live label only if the caption changed.
            ///
            /// @param node Candidate text node.
            /// @param value Replacement UTF-8 caption.
            void SetText(NodeID node, std::string_view value)
            {
                const Text* const shown = GetNodes().IsAlive(node) ? GetNodes().GetComponent<Text>(node) : nullptr;
                if (shown && shown->Value != value)
                {
                    GetNodes().Edit<Text>(node)->Value = value;
                }
            }

            /// Updates a live label only if the colour changed.
            ///
            /// @param node Candidate text node.
            /// @param tint Replacement colour.
            void SetTint(NodeID node, Colour tint)
            {
                const Text* const shown = GetNodes().IsAlive(node) ? GetNodes().GetComponent<Text>(node) : nullptr;
                if (shown && shown->Tint != tint)
                {
                    GetNodes().Edit<Text>(node)->Tint = tint;
                }
            }

            /// Changes visibility if the node still exists and the desired state differs.
            ///
            /// @param node Candidate scene node.
            /// @param visible Whether to show its subtree.
            void SetVisible(NodeID node, bool visible)
            {
                if (GetNodes().IsAlive(node) && GetNodes().GetTransform(node).Visible != visible)
                {
                    GetNodes().EditTransform(node).Visible = visible;
                }
            }

            /// Appends a selectable row with a focus highlight, left label and right status tag.
            ///
            /// @param parent List containing the row.
            /// @param label Caption to display.
            /// @param select Action returning the sound policy for this press.
            /// @param status Optional current tag formatter called during updates.
            /// @return New row handle.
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

            /// Creates the panel, ruler, status fields, tabs and scrolling view.
            void Build()
            {
                NodeTree& tree = GetNodes();
                tree.Edit<CanvasScaler>(tree.GetRoot())->Reference = FullCanvas;
                // The panel: the curtain, the rail and what it frames, overlaid.
                const NodeID panelNode = tree.Create(tree.GetRoot(), "panel");
                panel = panelNode;
                Layout& panelLayout = tree.EditLayout(panelNode);
                panelLayout.Width = Length::Fill();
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
                AddText(heading, "title", "bFoundry  /  DEBUG", HeadingSize, White, { 0.f, 0.5f });
                AddText(heading, "keys", "F7  Close     ESC  Back", TextSize, Faint, { 1.f, 0.5f });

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
                for (const auto& [of, label] : { std::pair{ Tab::Missions, "MISSIONS" }, std::pair{ Tab::Player, "PLAYER" }, std::pair{ Tab::Enemies, "ENEMIES" }, std::pair{ Tab::Films, "FILMS" }, std::pair{ Tab::Pages, "PAGES" }, std::pair{ Tab::Settings, "SETTINGS" }, std::pair{ Tab::CPU, "CPU" }, std::pair{ Tab::System, "SYSTEM" }, std::pair{ Tab::Physics, "PHYSICS" } })
                {
                    const NodeID node = tree.Create(tabRow, label);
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

            /// Activates a category, rebuilds its list and quietly focuses its tab.
            ///
            /// @param opened Category to display.
            void Show(Tab opened)
            {
                settings.Close();
                refill = false;
                noticeText.clear();
                showingHooks = false;
                confirmRetire = false;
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

            /// SNDChange, as the focus moves, but not where the overlay moves it itself.
            void Scrolled()
            {
                if (!quiet)
                {
                    PlaySound(black::FrontEnd::Sound::Scroll);
                }
            }

            /// Moves focus away from outgoing rows, resets scrolling and repopulates the selected tab.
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
                for (const auto& button : tabs)
                {
                    tree.Edit<Selectable>(button.Node)->Down = {};
                }
                scroll = 0.f;
                switch (tab)
                {
                case Tab::Physics:
                    FillPhysics();
                    break;
                case Tab::System:
                    counters = tree.Create(list, "counters");
                    tree.EditLayout(counters).Height = Length::Fixed(460.f);
                    tree.Add<PerformanceView>(counters, PerformanceView{ .Font = font, .Sample = {} });
                    break;
                case Tab::CPU:
                    FillCPU();
                    break;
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
                case Tab::Settings:
                    FillSettings();
                    break;
                case Tab::Pages:
                    FillPages();
                    break;
                }
                if (!rows.empty())
                {
                    const NodeID first = tree.Parent(rows.front().Label);
                    for (const TabButton& button : tabs)
                    {
                        tree.Edit<Selectable>(button.Node)->Down = first;
                        if (button.Of == tab)
                        {
                            tree.Edit<Selectable>(first)->Up = button.Node;
                        }
                    }
                }
            }

            /// Commands operate on captured history. Browsing pauses recording, leaving gameplay running.
            void FillPhysics()
            {
                auto& trace = tools.GetPhysics();
                AddRow(list, "RECORD SOLVER", [this, &trace]
                {
                    if (trace.IsRecording())
                    {
                        trace.Stop();
                        return Outcome::Acted;
                    }
                    ago = 0;
                    if (!trace.Start())
                    {
                        noticeText = "Solver unavailable for this release.";
                        return Outcome::Refused;
                    }
                    return Outcome::Acted;
                }, [&trace]
                {
                    return OnOff(trace.IsRecording());
                });
                AddRow(list, "PREVIOUS STEP", [this, &trace]
                {
                    if (ago + 1 >= trace.GetSize())
                    {
                        return Outcome::Refused;
                    }
                    trace.Stop();
                    ++ago;
                    return Outcome::Acted;
                }, [this, &trace]
                {
                    return std::format("{} STEPS   /   -{}", trace.GetSize(), ago);
                });
                AddRow(list, "NEXT STEP", [this]
                {
                    if (!ago)
                    {
                        return Outcome::Refused;
                    }
                    --ago;
                    return Outcome::Acted;
                });
                AddRow(list, "SOLVER TABLE", [this]
                {
                    switch (table)
                    {
                    case PhysicsView::Table::Bodies:
                        table = PhysicsView::Table::Contacts;
                        break;
                    case PhysicsView::Table::Contacts:
                        table = PhysicsView::Table::Joints;
                        break;
                    case PhysicsView::Table::Joints:
                        table = PhysicsView::Table::Bodies;
                        break;
                    }
                    GetNodes().Edit<PhysicsView>(physics)->First = 0;
                    return Outcome::Acted;
                }, [this]
                {
                    switch (table)
                    {
                    case PhysicsView::Table::Bodies:
                        return "BODIES";
                    case PhysicsView::Table::Contacts:
                        return "CONTACTS";
                    case PhysicsView::Table::Joints:
                        return "JOINTS / RAGDOLLS";
                    }
                    return "";
                });
                AddRow(list, "PROJECTION", [this]
                {
                    side = !side;
                    return Outcome::Acted;
                }, [this]
                {
                    return side ? "Z / Y" : "X / Y";
                });
                NodeTree& tree = GetNodes();
                physics = tree.Create(list, "solver");
                tree.EditLayout(physics).Height = Length::Fixed(336.f);
                tree.Add<PhysicsView>(physics, PhysicsView{ .Font = font, .Step = {} });
            }

            /// Presents a translation stage without changing translations in flight.
            ///
            /// @param first True for guest rewriting and false for host lowering.
            void AddStage(bool first)
            {
                using namespace bjit::magnum;
                AddRow(list, first ? "MAGNUM T1   /   GUEST" : "MAGNUM T2   /   HOST", [this, first]
                {
                    const Mode mode = GetMode();
                    const bool guest = first ? !UsesT1(mode) : UsesT1(mode);
                    const bool host = first ? UsesT2(mode) : !UsesT2(mode);
                    const Mode single = guest ? Mode::T1Only : Mode::T2Only;
                    if (guest == host)
                    {
                        SetMode(guest ? Mode::AtTranslation : Mode::Off);
                    }
                    else
                    {
                        SetMode(single);
                    }
                    confirmRetire = false;
                    noticeText = "New translations use these stages. Rebuild to apply them to cached code.";
                    return Outcome::Acted;
                }, [first]
                {
                    const Mode mode = GetMode();
                    return OnOff(first ? UsesT1(mode) : UsesT2(mode));
                });
            }

            /// Builds the title-thread controls. Instruction stops are always handled by the window loop.
            void FillCPU()
            {
                modRevision = GetRuntime().GetMods().GetRevision();
                if (showingHooks)
                {
                    FillHooks();
                    return;
                }
                auto& machine = *GetRunner().Machine;
                noticeText = "Translation changes affect new blocks. Rebuilding also retires cached code.";
                if (GetRuntime().HasInstructionPanel())
                {
                    AddRow(list, "INSTRUCTION DEBUGGER", []
                    {
                        GetRuntime().OpenInstructionPanel();
                        return Outcome::Sounded;
                    }, []
                    {
                        return "F6  PAUSE ALL";
                    });
                }
                else
                {
                    AddRow(list, "INSTRUCTION DEBUGGER", [this]
                    {
                        noticeText = "Start with --debugger --gpu-threads=2 to pause and step.";
                        return Outcome::Refused;
                    }, []
                    {
                        return "REQUIRES --debugger";
                    });
                }
                AddRow(list, "HOOKS", [this]
                {
                    showingHooks = true;
                    confirmRetire = false;
                    refill = true;
                    return Outcome::Acted;
                });
                if (machine.GetDebugger())
                {
                    noticeText = "Instruction debugging preserves guest boundaries. Magnum and translation rules are off.";
                    return;
                }
                AddStage(true);
                AddStage(false);
                listedRules = machine.GetTranslationRules();
                for (auto& rule : listedRules)
                {
                    const auto label = std::format("RULE   /   {}   /   {}", GetRuntime().OwnsRule(rule.ID) ? "bFoundry" : "external", rule.Name);
                    AddRow(list, label, [this, &rule, &machine]
                    {
                        if (!machine.SetTranslationRuleEnabled(rule.ID, !rule.Enabled))
                        {
                            refill = true;
                            return Outcome::Refused;
                        }
                        rule.Enabled = !rule.Enabled;
                        confirmRetire = false;
                        noticeText = "New translations use this rule selection. Rebuild to apply it to cached code.";
                        return Outcome::Acted;
                    }, [&rule]
                    {
                        return OnOff(rule.Enabled);
                    });
                }
                AddRow(list, "REBUILD CACHED CODE", [this, &machine]
                {
                    if (!confirmRetire)
                    {
                        confirmRetire = true;
                        noticeText = "Select again to retire all blocks. Old code stays allocated until exit.";
                        return Outcome::Acted;
                    }
                    confirmRetire = false;
                    machine.Retranslate(0, UINT32_MAX);
                    noticeText = "Cache retired. Blocks rebuild as the game reaches them.";
                    return Outcome::Acted;
                }, [this]
                {
                    return confirmRetire ? "CONFIRM" : "";
                });
            }

            /// Only hooks installed by live mods through their managed groups are editable from the title.
            void FillHooks()
            {
                noticeText = "Changing hooks can disrupt a mod. Internal and unmanaged hooks are read-only.";
                AddRow(list, "BACK TO CPU", [this]
                {
                    showingHooks = false;
                    refill = true;
                    return Outcome::Acted;
                });
                listedHooks = GetRunner().Machine->GetHookManager().GetHooks();
                auto& mods = GetRuntime().GetMods();
                std::stable_partition(listedHooks.begin(), listedHooks.end(), [&mods](const auto& hook)
                {
                    return mods.GetHookOwner(hook.ID).has_value();
                });
                for (auto& hook : listedHooks)
                {
                    const auto owner = mods.GetHookOwner(hook.ID);
                    const auto symbol = GetRuntime().GetSymbols().At(hook.Address);
                    const auto label = std::format("{}  /  {}  {:08X}  {}  #{}", owner.value_or("INTERNAL"), hook.Instruction ? "INS" : "CALL", hook.Address, symbol ? symbol->GetName() : "", std::to_underlying(hook.ID));
                    AddRow(list, label, [this, &mods, &hook]
                    {
                        if (!mods.SetHookEnabled(hook.ID, !hook.Enabled))
                        {
                            noticeText = "This hook has no active mod owner. Its registration was left alone.";
                            return Outcome::Refused;
                        }
                        hook.Enabled = !hook.Enabled;
                        noticeText = std::format("Hook #{} is {}. Existing calls can finish.", std::to_underlying(hook.ID), OnOff(hook.Enabled));
                        return Outcome::Acted;
                    }, [&hook, editable = owner.has_value()]
                    {
                        return editable ? OnOff(hook.Enabled) : "LOCKED";
                    });
                }
            }

            /// Populates the shared settings catalog without duplicating any setting or default.
            void FillSettings()
            {
                auto& texts = GetRuntime().GetTexts();
                languageRevision = texts.GetRevision();
                shownPage = settings.GetPage();
                if (!shownPage)
                {
                    noticeText = "SETTINGS   /   Select a category";
                    const auto* const game = black::Game::Get();
                    const auto menu = game && game->IsInMission() ? options::OptionMenus::Pause : options::OptionMenus::Title;
                    for (options::OptionPage* page : GetRuntime().GetOptions().GetEntries())
                    {
                        if (page->Rows.empty() || (page->Menus != options::OptionMenus::Both && page->Menus != menu))
                        {
                            continue;
                        }
                        AddRow(list, texts.Caption(page->Title, true), [this, page]
                        {
                            refill = settings.Open(page);
                            return refill ? Outcome::Acted : Outcome::Refused;
                        }, []
                        {
                            return ">";
                        });
                    }
                    return;
                }
                noticeText = std::format("{}   /   Left and right adjust    Enter selects    Esc returns", texts.Caption(shownPage->Title, true));
                for (std::size_t index = 0; index < shownPage->Rows.size(); ++index)
                {
                    AddRow(list, texts.Caption(shownPage->Rows[index].GetLabel(), true), [this, index]
                    {
                        int direction = 0;
                        const NodeTree& tree = GetNodes();
                        const NodeID tag = rows[index].Tag;
                        Affine inverse;
                        if (click && tree.World(tag).Invert(inverse))
                        {
                            const float x = inverse.Apply(*click).X;
                            const float width = tree.Slot(tag).Width;
                            if (x >= 0.f && x < width && shownPage->Rows[index].CanStep())
                            {
                                direction = x < width * 0.5f ? -1 : 1;
                            }
                        }
                        const bool acted = settings.Change(index, direction);
                        refill = shownPage != settings.GetPage();
                        return acted ? Outcome::Acted : Outcome::Refused;
                    }, [this, index]
                    {
                        const auto& row = shownPage->Rows[index];
                        if (!row.IsAvailable())
                        {
                            return std::string("UNAVAILABLE");
                        }
                        if (row.GetLinked())
                        {
                            return std::string(">");
                        }
                        const std::string value = GetRuntime().GetTexts().Caption(row.GetValue(), true);
                        return row.CanStep() && !value.empty() ? std::format("<  {}  >", value) : value;
                    });
                }
                for (std::size_t index = 0; index < shownPage->Actions.size(); ++index)
                {
                    const auto& action = shownPage->Actions[index];
                    if (action.Run && !action.Label.empty())
                    {
                        AddRow(list, texts.Caption(action.Label, true), [this, index]
                        {
                            return settings.Run(static_cast<options::OptionCommand>(index)) ? Outcome::Acted : Outcome::Refused;
                        }, [this, index]
                        {
                            const auto& row = shownPage->Actions[index];
                            return row.Enabled && !row.Enabled() ? "UNAVAILABLE" : "";
                        });
                    }
                }
                AddRow(list, "BACK", [this]
                {
                    Back();
                    return Outcome::Sounded;
                });
            }

            /// Offers input to binding capture first, then to the selected value before scene navigation.
            ///
            /// @param input Current unconsumed actions and pointer position.
            void UpdateSettings(SceneInput& input)
            {
                click = input.IsClicked() ? input.GetPointer() : std::nullopt;
                if (settings.GetPage() != shownPage || languageRevision != GetRuntime().GetTexts().GetRevision())
                {
                    refill = true;
                }
                if (refill || !shownPage || !IsInteractive())
                {
                    return;
                }
                std::size_t index = 0;
                while (index < shownPage->Rows.size() && GetNodes().Parent(rows[index].Label) != GetFocused())
                {
                    ++index;
                }
                black::MenuInput command = black::MenuInput::None;
                for (const auto& [action, code] : { std::pair{ MenuAction::Back, black::MenuInput::Back }, std::pair{ MenuAction::Confirm, black::MenuInput::Confirm }, std::pair{ MenuAction::Left, black::MenuInput::Left }, std::pair{ MenuAction::Right, black::MenuInput::Right }, std::pair{ MenuAction::Up, black::MenuInput::Up }, std::pair{ MenuAction::Down, black::MenuInput::Down } })
                {
                    if (input.Pressed(action))
                    {
                        command = code;
                        break;
                    }
                }
                if (settings.Command(index, command))
                {
                    input.ConsumeAll();
                }
                else if (index < shownPage->Rows.size() && (command == black::MenuInput::Left || command == black::MenuInput::Right))
                {
                    const bool left = command == black::MenuInput::Left;
                    input.Consume(left ? MenuAction::Left : MenuAction::Right);
                    if (settings.Change(index, left ? -1 : 1))
                    {
                        PlaySound(black::FrontEnd::Sound::Scroll);
                    }
                }
            }

            /// Adds the difficulty control and campaign rows in mission selector order.
            void FillMissions()
            {
                AddRow(list, "DIFFICULTY", [this]
                {
                    black::Game* const game = black::Game::Get();
                    if (!game)
                    {
                        return Outcome::Refused;
                    }
                    return tools.SetDifficulty((game->Difficulty + 1) % Difficulties.size()) ? Outcome::Acted : Outcome::Refused;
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

            /// Starts the first stage and closes the overlay before changing state.
            ///
            /// @note BLACK's mission selector starts through the opening film, while the pause menu's RESTART
            ///       enters immediately.
            /// @param level Game level identifier.
            /// @return Sounded after dispatch, Refused while loading, switching pages, missing a ready front end
            ///         or before player selection.
            Outcome StartMission(std::uint8_t level)
            {
                using foundry::debug::MissionStatus;
                switch (tools.CheckMission(level))
                {
                case MissionStatus::NoPlayer:
                    noticeText = "press start first";
                    break;
                case MissionStatus::ChangingPage:
                    noticeText = "not now: the front end is changing pages";
                    break;
                case MissionStatus::Loading:
                    noticeText = "not now: the game is loading";
                    break;
                case MissionStatus::Unavailable:
                case MissionStatus::InvalidLevel:
                    noticeText = "mission unavailable";
                    break;
                case MissionStatus::Ready:
                    Close();
                    PlaySound(black::FrontEnd::Sound::Proceed);
                    tools.StartMission(level);
                    return Outcome::Sounded;
                }
                return Outcome::Refused;
            }

            /// Keeps the overlay visible and returns input to the game for camera movement, matching an outside
            /// click.
            void Leave()
            {
                if (tab == Tab::Settings)
                {
                    settings.Close();
                    refill = true;
                }
                SetInteractive(false);
                SetModal(false);
            }

            /// Adds player state and free camera controls with live status tags.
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

            /// Offers one independent point per character type in the active level.
            void FillSpawns()
            {
                using foundry::debug::EnemyDirector;
                AddRow(list, "< ENEMIES", [this]
                {
                    spawning = false;
                    refill = true;
                    return Outcome::Acted;
                });
                std::vector<std::uint32_t> types;
                for (const foundry::debug::EnemySpawn& spawn : EnemyDirector::GetSpawns())
                {
                    if (std::ranges::find(types, spawn.Type) != types.end())
                    {
                        continue;
                    }
                    types.push_back(spawn.Type);
                    AddRow(list, std::format("SPAWN {}", EnemyDirector::CharacterName(spawn.Type)), [this, source = spawn.Source]
                    {
                        chosen = tools.GetEnemies().Spawn(source);
                        if (!chosen)
                        {
                            noticeText = "Spawn unavailable. Check the level and free character slots.";
                            return Outcome::Refused;
                        }
                        spawning = false;
                        refill = true;
                        noticeText = std::format("Spawned character #{} ahead of the camera.", *chosen + 1);
                        return Outcome::Acted;
                    });
                }
                noticeText = types.empty() ? "No independent enemy definitions in this level." : "Choose a character to place six metres ahead.";
            }

            /// Populates the AI overview or the selected character's detail rows.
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
                if (spawning)
                {
                    FillSpawns();
                    return;
                }
                AddRow(list, "SPAWN ENEMY", [this]
                {
                    spawning = true;
                    refill = true;
                    return Outcome::Acted;
                });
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

            /// Formats a character's health, activity and debug state.
            ///
            /// @param index Zero-based AI brain slot.
            /// @return Current status, or GONE after the brain disappears.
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

            /// Formats the current AI target.
            ///
            /// @param target Brain index or special target code.
            /// @return Player, point or character label, or NOBODY for an absent target.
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

            /// Adds the selected character's status and controls.
            ///
            /// @param index Zero-based AI brain slot.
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

            /// Adds playback controls and available front end films.
            void FillFilms()
            {
                auto& films = tools.GetFilms();
                AddRow(list, "STOP", [&films]
                {
                    return films.Stop() ? Outcome::Acted : Outcome::Refused;
                });
                AddRow(list, "SKIP", [&films]
                {
                    return films.Skip() ? Outcome::Acted : Outcome::Refused;
                });
                AddRow(list, "RESTART", [&films]
                {
                    return films.Restart() ? Outcome::Acted : Outcome::Refused;
                });
                AddRow(list, "LOOP", [&films]
                {
                    return films.SetLooping(!films.IsLooping()) ? Outcome::Acted : Outcome::Refused;
                }, [&films]
                {
                    return OnOff(films.IsLooping());
                });
                for (std::uint32_t film = 1; film < black::FrontEnd::FilmCount; film++)
                {
                    AddRow(list, std::format("{:02}  {}", film, FilmName(film)), [&films, film]
                    {
                        return films.Play(film) ? Outcome::Acted : Outcome::Refused;
                    }, [film]
                    {
                        const black::FrontEndState* const state = black::FrontEndState::Get();
                        if (state && state->StartedFilm == film && foundry::debug::FilmControl::IsPlaying(state->Films))
                        {
                            return std::string("PLAYING");
                        }
                        const black::FilmEntry* const entries = black::FrontEnd::Films.Get();
                        return std::string(entries && entries[film].Background ? "BACKGROUND" : "");
                    });
                }
            }

            /// Adds the native-page switch and links to the loaded movies.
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
                        if (frontEnd && black::FrontEnd::SamePage(frontEnd->GetPage(), page))
                        {
                            return std::string("SHOWN");
                        }
                        return std::string(pages.IsReplaced(page) ? "NATIVE" : "");
                    });
                }
            }

            /// Updates game, page and film summaries and the visible rows' status tags.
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
                    SetText(filmStatus, foundry::debug::FilmControl::IsPlaying(player) ? std::format("FILM  {:02} {}  STATE {:#04x}", state->StartedFilm, name, player.State) : std::string("FILM  stopped"));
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

            /// Tests the laid-out panel through its inverse transform.
            ///
            /// @param point Pointer in canvas coordinates.
            /// @return True inside its bounds, false for a singular transform.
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

            /// Scrolls the clipped list by wheel or keeps keyboard focus in view.
            ///
            /// @param input Input remaining for this panel.
            void Scroll(const SceneInput& input)
            {
                NodeTree& tree = GetNodes();
                const Rect& viewport = tree.Slot(view);
                const float most = std::max(tree.Slot(list).Height - viewport.Height, 0.f);
                if (tab == Tab::Physics)
                {
                    auto* graph = tree.Edit<PhysicsView>(physics);
                    graph->Showing = table;
                    graph->Side = side;
                    graph->Step = tools.GetPhysics().GetStep(ago);
                    graph->Scroll(static_cast<float>(input.GetWheel()), tree.Slot(physics).GetSize());
                }
                else if (tab == Tab::System)
                {
                    tree.Edit<PerformanceView>(counters)->Update(static_cast<float>(input.GetWheel()), tree.Slot(counters).GetSize());
                }
                else if (input.GetWheel() != 0 && input.GetPointer())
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

            FrontEndPageRegistry& pages;                           ///< Borrowed registry used by the native page toggle.
            foundry::debug::MissionTools& tools;                   ///< Borrowed runtime controls for the current mission.
            options::OptionNavigator settings;                     ///< Saves and releases the current page on exit.
            options::OptionPage* shownPage = nullptr;              ///< Page identity for detecting a removed mod tab.
            std::uint64_t languageRevision = 0;                    ///< Captions shown by the current list.
            std::optional<Point> click;                            ///< Pointer position during activation of a value.
            NodeID physics;                                        ///< Active solver diagram.
            std::size_t ago = 0;                                   ///< Steps back from newest in the trace.
            PhysicsView::Table table = PhysicsView::Table::Bodies; ///< Selected physics table.
            bool side = false;                                     ///< Side projection of the solver axes.
            NodeID counters;                                       ///< Valid only on the system tab.
            TextFont font;                                         ///< Selected native or game face for labels.
            Tab tab = Tab::Missions;                               ///< Category currently displayed.
            bool showingHooks = false;                             ///< CPU subpage for active hook registrations.
            bool confirmRetire = false;                            ///< Whether the next rebuild request should retire all blocks.
            std::uint64_t modRevision = 0;                         ///< Mod catalog revision of the current CPU page.
            std::vector<bjit::hook::Info> listedHooks;             ///< Installation snapshots, never borrowed callbacks.
            std::vector<bjit::guest::TranslationRule> listedRules; ///< Rule snapshot in matching order.
            std::vector<TabButton> tabs;                           ///< Focusable controls in tab order.
            std::vector<Row> rows;                                 ///< Current list controls in display order.
            NodeID panel;                                          ///< Parent of the complete overlay and hit area for leaving focus.
            NodeID ticks;                                          ///< Scrolling graduations beside the controls.
            float tickPhase = 0.f;                                 ///< Vertical offset within a single tick spacing.
            NodeID gameStatus;                                     ///< Text summarizing the current game state.
            NodeID pageStatus;                                     ///< Text identifying the active page.
            NodeID filmStatus;                                     ///< Text identifying current playback.
            NodeID notice;                                         ///< Label for feedback on an unavailable action.
            std::string noticeText;                                ///< Feedback retained until the next refresh or replacement.
            NodeID view;                                           ///< Clip restricting drawing to the visible list.
            NodeID list;                                           ///< Stack translated within the viewport.
            float scroll = 0.f;                                    ///< Current vertical scroll distance in canvas units.
            NodeID focused;                                        ///< Previous focus used to detect a move requiring scrolling.
            bool pointerMoved = false;                             ///< Whether the pointer moved or clicked on the previous update.
            std::vector<std::string> listedPages;                  ///< Snapshot of the last page enumeration.
            /// Last observed AI slots and their body identities.
            std::vector<std::pair<std::uint32_t, const black::Character*>> listedBrains;
            /// The character the ENEMIES tab shows, by its brain's index.
            std::optional<std::uint32_t> chosen;
            bool spawning = false; ///< Show the current mission's available enemy types.
            /// The rows are to be made again at the next update.
            bool refill = false;
            float sincePages = 0.f; ///< Seconds since the last page or character enumeration.
            /// While the overlay moves the focus itself, which sounds nothing.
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
