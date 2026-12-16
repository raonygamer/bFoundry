#include <foundry/ui/debug/DebugTab.hpp>
#include <foundry/ui/debug/DebugWorkspace.hpp>
#include <foundry/ui/debug/WindowPlacement.hpp>

#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Selectable.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace foundry::ui::debug
{
    namespace
    {
        using namespace scene;

        constexpr auto Ink = RGBA(173, 210, 191);    ///< Idle labels.
        constexpr auto Gold = RGBA(245, 204, 128);   ///< Pinned tools.
        constexpr auto Bright = RGBA(241, 246, 244); ///< Focused labels.
        constexpr auto Bar = RGBA(19, 41, 36, 247);  ///< Window trim.
        constexpr float Top = 32.f;                  ///< Clearance for the launcher.
        constexpr float Rim = 5.f;                   ///< Separation at dock boundaries.
        constexpr float Header = 25.f;               ///< Title and control height.
        constexpr float Button = 50.f;               ///< Width of each title control.
        constexpr float Grip = 20.f;                 ///< Resize corner width.

        /// Layout defaults by tool.
        struct Spec
        {
            std::string_view Title; ///< Launcher and title.
            Point Size;             ///< Initial floating dimensions.
            bool Search = false;    ///< Include a text filter.
        };

        /// Matches Tool order.
        constexpr std::array<Spec, 13> Tools = { { { "MISSIONS", { 450, 328 } }, { "PLAYER", { 438, 328 } }, { "ENEMIES", { 494, 540 }, true }, { "FILMS", { 456, 484 }, true }, { "PAGES", { 484, 458 }, true }, { "SETTINGS", { 560, 524 }, true }, { "CPU", { 574, 292 } }, { "FUNCTIONS", { 1300, 694 }, true }, { "HOOKS", { 616, 532 }, true }, { "SYSTEM", { 472, 508 } }, { "THREADS", { 534, 444 }, true }, { "SCENE", { 454, 484 } }, { "PHYSICS", { 1108, 632 } } } };

        /// @param tree Scene node storage.
        /// @param node Box to arrange.
        /// @param bounds Parent-local placement.
        void Place(NodeTree& tree, NodeID node, Rect bounds)
        {
            Layout& layout = tree.EditLayout(node);
            layout.Margin = { bounds.X, bounds.Y, 0.f, 0.f };
            layout.Width = Length::Fixed(bounds.Width);
            layout.Height = Length::Fixed(bounds.Height);
            tree.EditTransform(node).Clip = Rect{ 0, 0, bounds.Width, bounds.Height };
        }

        /// @param tree Owning scene.
        /// @param parent Label container.
        /// @param font Workspace face.
        /// @param value Initial label.
        /// @param tint Initial colour.
        /// @return New label.
        NodeID Caption(NodeTree& tree, NodeID parent, TextFont font, std::string_view value, Colour tint)
        {
            const NodeID node = tree.Create(parent, "caption");
            tree.Add<Text>(node, Text{ .Value = std::string(value), .Size = 15.f, .Tint = tint, .Align = { .5f, .5f }, .Font = font });
            return node;
        }

        /// @param size Logical canvas.
        /// @return Desktop with the launcher excluded.
        Rect Available(Point size)
        {
            return { 0, Top, size.X, size.Y - Top };
        }
    }

    bool MatchesFilter(std::string_view text, std::string_view query)
    {
        const auto fold = [](char c)
        {
            return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : static_cast<int>(c);
        };
        return query.empty() || !std::ranges::search(text, query, {}, fold, fold).empty();
    }

    /// All handles and interaction state of one open tool.
    struct DebugWorkspace::Window : WindowPlacement
    {
        Tool Kind;                         ///< Stable launcher identity.
        NodeID Root;                       ///< Clipped frame.
        NodeID Title;                      ///< Title bar background.
        NodeID Pin;                        ///< Passive display toggle.
        NodeID Close;                      ///< Close the current tool.
        NodeID GripNode;                   ///< Corner grip.
        NodeID Contents;                   ///< Tool body excluding trim.
        NodeID Expand;                     ///< Maximise or restore.
        NodeID Filter;                     ///< Optional query field.
        bool Pinned = false;               ///< Keep visible during gameplay.
        std::string Query;                 ///< Current search term.
        std::unique_ptr<ToolContent> Body; ///< Tool state and callbacks.
    };

    DebugWorkspace::DebugWorkspace(TextFont face, Factory make, std::function<void()> click) :
        font(face),
        create(std::move(make)),
        sound(std::move(click))
    {
        SetLayer(SceneLayer::Overlay);
        NodeTree& tree = GetNodes();
        auto* scaler = tree.Edit<CanvasScaler>(tree.GetRoot());
        scaler->Scaling = CanvasScaler::Mode::Expand;
        scaler->FollowsUIScale = false;
        scaler->Reference = { 1536, 864 };
        surface = tree.Create(tree.GetRoot(), "desktop");
        strip = tree.Create(surface, "tools");
        tree.EditLayout(strip).Height = Length::Fixed(Top - Rim);
        tree.Add<Fill>(strip, Fill{ .Tint = RGBA(8, 19, 17, 248) });
        const NodeID buttons = tree.Create(strip, "launcher");
        tree.Add<Stack>(buttons, Stack{ .Direction = Stack::Axis::Horizontal });
        const NodeID brand = Caption(tree, buttons, font, "F7 / PLAY", Gold);
        Selectable play;
        play.OnSelect = [this]
        {
            SetEditing(false);
        };
        tree.Add<Selectable>(brand, std::move(play));
        const NodeID watch = Caption(tree, buttons, font, "F4 / WATCH", Gold);
        Selectable observe;
        observe.OnSelect = [this]
        {
            SetEditing(false, true);
        };
        tree.Add<Selectable>(watch, std::move(observe));
        static_assert(Tools.size() == static_cast<std::size_t>(Tool::Extension));
        const auto tabs = DebugTab::Registered();
        for (std::size_t i = 0; i < Tools.size() + tabs.size(); ++i)
        {
            const auto* extension = i < Tools.size() ? nullptr : tabs[i - Tools.size()];
            if (i >= Tools.size() && !extension)
                continue;
            const std::string_view title = extension ? std::string_view(extension->GetCaption()) : Tools[i].Title;
            const NodeID button = tree.Create(buttons, title);
            const NodeID label = Caption(tree, button, font, title, Ink);
            const auto tool = static_cast<Tool>(i);
            Selectable target;
            target.OnFocus = [this, label]
            {
                GetNodes().Edit<Text>(label)->Tint = Bright;
            };
            target.OnBlur = [this, label]
            {
                GetNodes().Edit<Text>(label)->Tint = Ink;
            };
            target.OnSelect = [this, tool]
            {
                Open(tool);
                sound();
            };
            tree.Add<Selectable>(button, std::move(target));
        }
        preview = tree.Create(surface, "dock");
        tree.Add<Fill>(preview, Fill{ .Tint = RGBA(126, 213, 185, 60) });
        tree.EditTransform(preview).Visible = false;
    }

    DebugWorkspace::~DebugWorkspace() = default;

    void DebugWorkspace::Open(Tool tool)
    {
        for (const auto& open : windows)
        {
            if (open->Kind == tool)
            {
                Raise(*open);
                return;
            }
        }
        NodeTree& tree = GetNodes();
        const auto index = static_cast<std::size_t>(tool);
        const auto tabs = DebugTab::Registered();
        if (index >= Tools.size() && (index - Tools.size() >= tabs.size() || !tabs[index - Tools.size()]))
            return;
        const Spec spec = index < Tools.size() ? Tools[index] : Spec{ tabs[index - Tools.size()]->GetCaption(), { 540, 530 }, true };
        auto window = std::make_unique<Window>();
        window->Kind = tool;
        const float stagger = 28.f * static_cast<float>(windows.size() / 2);
        const float x = windows.size() % 2 == 0 ? Rim + stagger : size.X - spec.Size.X - stagger - Rim;
        window->Floating = { x, Top + Rim + stagger, spec.Size.X, spec.Size.Y };
        const NodeID root = tree.Create(surface, spec.Title);
        window->Root = root;
        tree.MoveBefore(root, preview);
        tree.Add<Fill>(root, Fill{ .Tint = RGBA(7, 16, 15, 237) });
        window->Title = tree.Create(root, "title");
        tree.EditLayout(window->Title).Height = Length::Fixed(Header);
        tree.Add<Fill>(window->Title, Fill{ .Tint = Bar });
        const NodeID name = Caption(tree, window->Title, font, spec.Title, Bright);
        tree.Edit<Text>(name)->Align.X = 0.f;
        tree.EditLayout(name).Margin.Left = 12.f;
        const auto control = [&](std::string_view label, float offset)
        {
            const NodeID node = Caption(tree, window->Title, font, label, Ink);
            Layout& layout = tree.EditLayout(node);
            layout.Align.X = 1.f;
            layout.Width = Length::Fixed(Button);
            layout.Margin.Right = offset * Button;
            return node;
        };
        window->Pin = control("PIN", 2);
        window->Expand = control("MAX", 1);
        window->Close = control("X", 0);
        if (spec.Search)
        {
            const NodeID field = tree.Create(root, "filter");
            tree.EditLayout(field).Height = Length::Fixed(Header);
            tree.EditLayout(field).Margin.Top = Header;
            tree.Add<Fill>(field, Fill{ .Tint = RGBA(1, 7, 6, 205) });
            window->Filter = Caption(tree, field, font, "/  FILTER", Ink);
            tree.Edit<Text>(window->Filter)->Align.X = 0.f;
            tree.EditLayout(window->Filter).Margin.Left = 12.f;
        }
        const NodeID body = tree.Create(root, "body");
        tree.EditLayout(body).Margin.Top = spec.Search ? 2.f * Header : Header;
        const NodeID grip = Caption(tree, root, font, "//", Ink);
        tree.EditLayout(grip).Align = { 1, 1 };
        tree.EditLayout(grip).Width = Length::Fixed(Grip);
        tree.EditLayout(grip).Height = Length::Fixed(Grip);
        window->GripNode = grip;
        window->Contents = body;
        window->Body = create(*this, tool, body);
        Arrange(*window);
        if (!windows.empty())
        {
            tree.Edit<Fill>(windows.back()->Title)->Tint = Bar;
        }
        windows.push_back(std::move(window));
        Raise(*windows.back());
    }

    void DebugWorkspace::ClearFilter(Tool tool)
    {
        for (const auto& window : windows)
            if (window->Kind == tool)
                window->Query.clear();
    }

    void DebugWorkspace::Raise(Window& window)
    {
        if (&window != windows.back().get())
        {
            GetNodes().Edit<Fill>(windows.back()->Title)->Tint = Bar;
            const auto found = std::ranges::find(windows, &window, &std::unique_ptr<Window>::get);
            std::rotate(found, found + 1, windows.end());
            GetNodes().MoveBefore(window.Root, preview);
        }
        GetNodes().Edit<Fill>(window.Title)->Tint = RGBA(40, 76, 64, 255);
    }

    void DebugWorkspace::CloseFront()
    {
        Focus({});
        auto& window = *windows.back();
        window.Body->Suspend();
        GetNodes().Destroy(window.Root);
        windows.pop_back();
        if (!windows.empty())
        {
            Raise(*windows.back());
        }
    }

    void DebugWorkspace::SetEditing(bool edit, bool observe)
    {
        watching = !edit && observe;
        SetInteractive(edit);
        SetModal(edit);
        SetWantsText(false);
        dragging = nullptr;
        Focus({});
        NodeTree& tree = GetNodes();
        tree.EditTransform(strip).Visible = edit;
        tree.EditTransform(preview).Visible = false;
        for (auto& window : windows)
        {
            tree.EditTransform(window->Root).Visible = edit || watching || window->Pinned;
            for (NodeID handle : { window->Pin, window->Expand, window->Close, window->GripNode })
            {
                tree.EditTransform(handle).Visible = edit;
            }
            if (window->Filter)
            {
                tree.EditTransform(tree.Parent(window->Filter)).Visible = edit;
                tree.EditLayout(window->Contents).Margin.Top = edit ? 2.f * Header : Header;
            }
            tree.EditTransform(window->Root).Opacity = edit ? 1.f : .84f;
            if (!edit && !watching && !window->Pinned)
            {
                window->Body->Suspend();
            }
        }
    }

    bool DebugWorkspace::Back()
    {
        if (windows.empty())
        {
            SetEditing(false);
        }
        else if (!windows.back()->Body->Back())
        {
            CloseFront();
            sound();
        }
        return true;
    }

    void DebugWorkspace::Arrange(Window& window)
    {
        window.Fit(Available(size), { 380.f, 156.f });
        Place(GetNodes(), window.Root, window.Bounds);
        GetNodes().Edit<Text>(window.Expand)->Value = window.Tile.Width > 0.f ? "FREE" : "MAX";
    }

    void DebugWorkspace::Route(SceneInput& sample)
    {
        NodeTree& tree = GetNodes();
        Affine inverse;
        const auto pointer = sample.GetPointer();
        const bool located = pointer && tree.World(surface).Invert(inverse);
        const Point cursor = located ? inverse.Apply(*pointer) : Point{};
        if (dragging)
        {
            Window& window = *dragging;
            const Rect tile = !resizing && located ? WindowPlacement::Target(cursor, Available(size)) : Rect{};
            if (located)
            {
                window.Move(cursor, grab, resizing);
            }
            if (!sample.IsPointerHeld())
            {
                dragging = nullptr;
                window.Tile = tile;
            }
            tree.EditTransform(preview).Visible = dragging && tile.Width > 0.f;
            if (dragging && tile.Width > 0.f)
            {
                Place(tree, preview, WindowPlacement::Dock(tile, Available(size)));
            }
            Arrange(window);
            sample.ConsumeAll();
            return;
        }

        if (sample.IsClicked())
        {
            SetWantsText(false);
        }
        if (located && cursor.Y >= Top)
        {
            Window* hit = nullptr;
            for (auto it = windows.rbegin(); it != windows.rend(); ++it)
            {
                if ((*it)->Bounds.Contains(cursor))
                {
                    hit = it->get();
                    break;
                }
            }
            if (hit && cursor.Y >= hit->Bounds.Y + (hit->Filter ? Header * 2.f : Header))
            {
                hovered = hit;
            }
            if (!hit)
            {
                if (sample.IsClicked())
                {
                    const Point point = { cursor.X / size.X, cursor.Y / size.Y };
                    if (windows.empty() || !windows.back()->Body->Pick(point))
                    {
                        SetEditing(false);
                    }
                    else
                    {
                        sound();
                    }
                    sample.ConsumeAll();
                    return;
                }
                sample.ConsumePointer();
            }
            else if (sample.IsClicked())
            {
                Raise(*hit);
                const Rect bounds = hit->Bounds;
                const Point local = cursor - bounds.GetOrigin();
                const float right = bounds.Width - local.X;
                if (local.Y < Header)
                {
                    if (right < Button)
                    {
                        CloseFront();
                        sound();
                    }
                    else if (right < 2.f * Button)
                    {
                        hit->Tile = hit->Tile.Width > 0.f ? Rect{} : Rect{ 0, 0, 1, 1 };
                        Arrange(*hit);
                        sound();
                    }
                    else if (right < 3.f * Button)
                    {
                        hit->Pinned = !hit->Pinned;
                        auto* pin = tree.Edit<Text>(hit->Pin);
                        pin->Tint = hit->Pinned ? Gold : Ink;
                        pin->Value = hit->Pinned ? "UNPIN" : "PIN";
                        sound();
                    }
                    else
                    {
                        dragging = hit;
                        resizing = false;
                        grab = hit->Grab(cursor, false);
                    }
                    sample.ConsumeAll();
                    return;
                }
                if (right < Grip && local.Y > bounds.Height - Grip)
                {
                    dragging = hit;
                    resizing = true;
                    grab = hit->Grab(cursor, true);
                    sample.ConsumeAll();
                    return;
                }
                SetWantsText(hit->Filter && local.Y < 2.f * Header);
            }
            else if (hit != windows.back().get() && sample.GetWheel() == 0)
            {
                sample.ConsumePointer();
            }
        }
        if (WantsText() && !windows.empty())
        {
            auto& query = windows.back()->Query;
            if (sample.IsKeyPressed(input::keys::Escape) || sample.IsKeyPressed(input::keys::Enter))
            {
                SetWantsText(false);
            }
            else if (sample.IsKeyPressed(input::keys::Delete))
            {
                query.clear();
            }
            else if (sample.IsKeyPressed(input::keys::Backspace) && !query.empty())
            {
                query.pop_back();
            }
            for (const char32_t character : sample.GetText())
            {
                if (character >= 32 && character < 127 && query.size() < (windows.back()->Kind == Tool::Functions ? 192u : 36u))
                {
                    query.push_back(static_cast<char>(character));
                }
            }
            sample.ConsumeAll();
        }
    }

    void DebugWorkspace::Update(const FrameTime& time, SceneInput& sample)
    {
        NodeTree& tree = GetNodes();
        const Point extent = tree.Slot(surface).GetSize();
        if (extent.X < 380.f || extent.Y < 200.f)
        {
            return;
        }
        if (extent != size)
        {
            size = extent;
            for (auto& window : windows)
            {
                Arrange(*window);
            }
        }
        if (IsInteractive() && std::exchange(first, false))
        {
            Open(Tool::Missions);
        }
        hovered = nullptr;
        if (IsInteractive())
        {
            Route(sample);
        }

        for (auto& window : windows)
        {
            if (!IsInteractive() && !watching && !window->Pinned)
            {
                continue;
            }
            const bool active = IsInteractive() && window == windows.back();
            if (window->Filter)
            {
                const bool typing = active && WantsText();
                const auto* field = tree.GetComponent<Text>(window->Filter);
                const auto tint = typing ? Gold : Ink;
                const auto hint = window->Kind == Tool::Functions ? "/  Name, 0x address or sig 55 8B EC ?" : "/  FILTER";
                const std::string value = window->Query.empty() && !typing ? hint : "/  " + window->Query + (typing ? "_" : "");
                if (field->Value != value || field->Tint != tint)
                {
                    auto* label = tree.Edit<Text>(window->Filter);
                    label->Value = value;
                    label->Tint = tint;
                }
            }
            SceneInput none;
            window->Body->Update(time, active ? sample : none, window->Query, active, window.get() == hovered ? sample.GetWheel() : 0);
        }
    }
}
