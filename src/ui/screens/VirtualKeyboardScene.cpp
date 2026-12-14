#include <foundry/ui/screens/VirtualKeyboardScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/i18n/Message.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/Navigation.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/MenuEvents.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using namespace scene;
        using black::MenuInput;
        using options::NativeOption;
        /// One selectable profile keyboard cell.
        using Key = ProfileKeyboard::Key;
        /// Active profile keyboard layout.
        using Mode = ProfileKeyboard::Mode;

        constexpr Colour Outline = ShadedFromARGB(0xFF65997F); ///< VirtualKeyboard.Keyboard key borders.
        constexpr Colour Black = ShadedFromARGB(0xFF000000);   ///< Board and key interiors.
        constexpr float BoardWidth = 490.f;                    ///< Width of the Keyboard background.
        constexpr float KeyHeight = 26.f;                      ///< Height shared by all five rows.
        constexpr float KeyGap = 6.f;                          ///< Separation between keys on either axis.
        constexpr float KeyWidth = 28.f;                       ///< Width of a character key.
        constexpr float Inset = 10.f;                          ///< Distance from the board edge to the key rows.
        constexpr float Inside = BoardWidth - 2.f * Inset;     ///< Width of a full row.
        constexpr float NameSize = 20.f;                       ///< VirtualKeyboard result field size.

        /// Creates a framed field with room for its interior.
        ///
        /// @param tree Page nodes.
        /// @param parent Row or column receiving the field.
        /// @param name Field identifier.
        /// @param size Outer dimensions.
        /// @param tint Interior colour.
        /// @return Interior node.
        NodeID Framed(NodeTree& tree, NodeID parent, std::string_view name, Point size, Colour tint)
        {
            const auto edge = Box(tree, parent, name, size);
            tree.Add<Fill>(edge, Fill{ .Tint = Outline });
            tree.EditLayout(edge).Padding = { 2.f, 2.f, 2.f, 2.f };
            const auto inner = tree.Create(edge, "interior");
            tree.Add<Fill>(inner, Fill{ .Tint = tint });
            return inner;
        }

        /// Resolves the width from the span of columns occupied by a button.
        ///
        /// @param key Button index.
        /// @return Width in board units.
        float Width(std::size_t key)
        {
            if (key == Key::Space)
            {
                return Inside;
            }
            if (key == Key::Previous || key == Key::Next)
            {
                return KeyWidth * 2.f + KeyGap;
            }
            return key % 11 == 0 ? Inside - 10.f * (KeyGap + KeyWidth) : KeyWidth;
        }
    }

    std::unique_ptr<PageScene> VirtualKeyboardScene::Make(GPointer<const char>)
    {
        if (!NativeOption("FE_KeyBoardDone").Available() || !NativeOption("MemcardSelectOption").Available() || !NativeOption::Integer(game::NameHash("FE_MemcardOptionSelected")))
        {
            return nullptr;
        }
        KeyboardBuilding setup;
        setup.Initial = NativeOption::String(game::NameHash("Str_KeyboardIn"));
        GetRuntime().GetEvents().Publish(setup);
        return std::unique_ptr<PageScene>(new VirtualKeyboardScene(setup));
    }

    VirtualKeyboardScene::VirtualKeyboardScene(const KeyboardBuilding& setup) :
        MenuPageScene({ .Logo = false, .Title = {}, .Body = {}, .Rows = {}, .TextAnim = MenuTextAnim::None, .LeftRuler = RulerType::PlainBar, .Rulers = MenuRulers::Keyboard, .Prompts = {} }),
        editor(setup.Initial),
        selected(setup.Focus < Key::Count ? setup.Focus : 0),
        window(AddWindowContent())
    {
        auto& tree = GetNodes();
        const auto canvas = tree.Create(window, "keyboard-canvas");
        tree.Add<CanvasScaler>(canvas, CanvasScaler{ .Scaling = CanvasScaler::Mode::Bounded, .Reference = { BoardWidth + 12.f, 362.f } });
        Build(canvas);
        tree.Edit<Fill>(keys[selected].Edge)->Tint = Shaded;
        ShowName();
        ShowLayer();
    }

    void VirtualKeyboardScene::Build(NodeID canvas)
    {
        auto& tree = GetNodes();
        panel = Box(tree, canvas, "keyboard", { BoardWidth, 304.f });
        tree.EditLayout(panel).Align = { 0.5f, 0.72f };
        tree.Add<Stack>(panel, Stack{ .Spacing = 18.f });
        const auto board = Framed(tree, panel, "board", { BoardWidth, 218.f }, Black);
        tree.EditLayout(board).Padding = { Inset - 2.f, Inset - 2.f, Inset - 2.f, Inset - 2.f };
        tree.Add<Stack>(board, Stack{ .Spacing = KeyGap });
        const auto entry = Framed(tree, board, "name", { Inside, 32.f }, ShadedFromARGB(0xFF487965));
        tree.EditLayout(entry).Padding.Left = 6.f;
        tree.EditTransform(entry).Clip = Rect{ 0.f, 0.f, Inside - 4.f, 28.f };
        field = tree.Create(entry, "result");
        tree.Add<Text>(field, Text{ .Size = NameSize, .Tint = Shaded, .Align = { 0.f, 0.5f }, .Capitals = true });
        AddLabel(field, {});
        caret = Box(tree, entry, "caret", { 14.f, 16.f });
        tree.EditLayout(caret).Align.Y = 0.5f;
        tree.Add<Fill>(caret, Fill{ .Tint = ShadedFromARGB(0xFF183627) });

        NodeID row = {};
        for (std::size_t index = 0; index < keys.size(); ++index)
        {
            if (index % 11 == 0 || index == Key::Space)
            {
                row = Box(tree, board, "row", { Inside, KeyHeight });
                tree.Add<Stack>(row, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = KeyGap });
            }
            const auto inside = Framed(tree, row, "key", { Width(index), KeyHeight }, Black);
            auto& button = keys[index];
            button.Edge = tree.Parent(inside);
            button.Label = tree.Create(inside, "label");
            tree.Add<Text>(button.Label, Text{ .Size = 15.f, .Tint = Shaded, .Align = { 0.5f, 0.5f }, .Capitals = true });
            MenuLabel label = {};
            switch (index)
            {
            case Key::Done:
                label = MenuLabel::GameString("$FE_KEYBOARDDONE");
                break;
            case Key::Backspace:
                label = MenuLabel::GameString("$FE_KEYBOARDBACKSPACE");
                break;
            case Key::Space:
                label = MenuLabel::GameString("$FE_KEYBOARDSPACE");
                break;
            case Key::Previous:
            case Key::Next:
                label = MenuLabel::Literal(index == Key::Previous ? "<" : ">");
                break;
            default:
                break;
            }
            AddLabel(button.Label, label);
        }
        const auto strip = Box(tree, panel, "prompts", { BoardWidth, 68.f });
        tree.EditLayout(strip).Padding.Left = Inset;
        tree.Add<Stack>(strip, Stack{ .Spacing = 2.f });
        std::size_t index = 0;
        for (auto prompt : { ButtonPromptBlueprint::Select({}), ButtonPromptBlueprint::Confirm({}), ButtonPromptBlueprint::Back({}) })
        {
            prompt.Size = 15.f;
            prompt.Tint = Shaded;
            footer[index++] = prompt.Construct(tree, strip);
        }
        AddLabel(tree.Find(footer[0], "label"), MenuLabel::GameString("$FE_SELECT"));
        AddLabel(tree.Find(footer[1], "label"), MenuLabel::GameString("$FE_CONFIRM"));
        AddLabel(tree.Find(footer[2], "label"), {});
    }

    void VirtualKeyboardScene::ShowLayer()
    {
        const auto mode = editor.GetMode();
        accents = GameStringText(keys[Key::Accents].Label, mode == Mode::Accents ? "$FE_KEYBOARDALPHABET" : "$FE_KEYBOARDACCENTS");
        symbols = GameStringText(keys[Key::Symbols].Label, mode == Mode::Symbols ? "$FE_KEYBOARDALPHABET" : "$FE_KEYBOARDSYMBOLS");
        for (std::size_t index = 0; index < keys.size(); ++index)
        {
            if (const auto code = editor.Character(index))
            {
                GetNodes().Edit<Text>(keys[index].Label)->Value = i18n::Message::FromUTF16({ &code, 1 });
            }
        }
    }

    void VirtualKeyboardScene::ShowName()
    {
        auto& tree = GetNodes();
        prefix = i18n::Message::FromUTF16(editor.Prefix());
        tree.Edit<Text>(field)->Value = i18n::Message::FromUTF16(editor.Name());
        back = GameStringText(tree.Find(footer[2], "label"), editor.Name().empty() ? "$FE_BACK" : "$FE_KEYBOARDBACKSPACE");
        measuredOn = {};
        blink = 0.f;
    }

    void VirtualKeyboardScene::Select(std::size_t index)
    {
        if (selected == index)
        {
            return;
        }
        MenuFocusChanged event(Movie, *this, selected, index);
        auto& tree = GetNodes();
        tree.Edit<Fill>(keys[selected].Edge)->Tint = Outline;
        selected = index;
        tree.Edit<Fill>(keys[selected].Edge)->Tint = Shaded;
        Play(black::FrontEnd::Sound::Scroll);
        GetRuntime().GetEvents().Publish(event);
    }

    void VirtualKeyboardScene::FrontEndUpdate(black::FrontEnd& frontEnd)
    {
        const auto gesture = TakePointer();
        if (frontEnd.PageState != black::FrontEnd::RunningPage || !frontEnd.GetRequested().empty())
        {
            return;
        }
        auto command = frontEnd.Input;
        if (gesture && command == MenuInput::None && GetNodes().Opacity(panel) > 0.f)
        {
            if (gesture->Wheel)
            {
                command = gesture->Wheel > 0 ? MenuInput::Up : MenuInput::Down;
            }
            else
            {
                for (std::size_t index = 0; index < keys.size(); ++index)
                {
                    if (HitTest(GetNodes(), keys[index].Edge, gesture->Position))
                    {
                        Select(index);
                        if (gesture->Clicked)
                        {
                            command = MenuInput::Confirm;
                        }
                        break;
                    }
                }
                if (gesture->Clicked && HitTest(GetNodes(), footer[1], gesture->Position))
                {
                    command = MenuInput::Confirm;
                }
                if (gesture->Clicked && HitTest(GetNodes(), footer[2], gesture->Position))
                {
                    command = MenuInput::Back;
                }
            }
        }
        DispatchInput(frontEnd, command, selected);
    }

    bool VirtualKeyboardScene::HandleInput(black::FrontEnd&, MenuInput input, std::optional<std::size_t>)
    {
        if (input < MenuInput::Up || input > MenuInput::Right)
        {
            return false;
        }
        Select(ProfileKeyboard::Neighbour(selected, input));
        return true;
    }

    bool VirtualKeyboardScene::Edit(std::size_t key)
    {
        const auto old = editor.GetMode();
        if (!editor.Press(key))
        {
            return false;
        }
        if (old == editor.GetMode())
        {
            ShowName();
        }
        else
        {
            ShowLayer();
        }
        KeyboardEdited event(editor, key);
        GetRuntime().GetEvents().Publish(event);
        return true;
    }

    bool VirtualKeyboardScene::Confirm(black::FrontEnd&, std::size_t)
    {
        if (selected != Key::Done)
        {
            return Edit(selected);
        }
        const auto name = i18n::Message::FromUTF16(editor.Name());
        KeyboardSubmitting event;
        event.Text = name;
        GetRuntime().GetEvents().Publish(event);
        return !event.Cancel && NativeOption::Queue("FE_KeyBoardDone", name);
    }

    bool VirtualKeyboardScene::GoBack(black::FrontEnd&)
    {
        if (!editor.Name().empty())
        {
            return Edit(Key::Backspace);
        }
        return NativeOption::QueueSelection("MemcardSelectOption", game::NameHash("FE_MemcardOptionSelected"), 1);
    }

    void VirtualKeyboardScene::Update(const FrameTime& time, SceneInput& input)
    {
        auto& tree = GetNodes();
        const float frame = GetMainFrame();
        const float fade = std::clamp(std::min((frame - 23.f) / 6.f, (34.f - frame) / 5.f), 0.f, 1.f);
        if (tree.GetTransform(panel).Opacity != fade)
        {
            tree.EditTransform(panel).Opacity = fade;
        }
        MenuPageScene::Update(time, input);
        ClipWindowContent(window);
        accents.Refresh(tree);
        symbols.Refresh(tree);
        back.Refresh(tree);
        const auto& surface = tree.GetSurface();
        const auto* text = std::as_const(tree).GetComponent<Text>(field);
        if (surface != measuredOn || text->Font != measuredFont)
        {
            measuredOn = surface;
            measuredFont = text->Font;
            advance = surface.Text && !prefix.empty() ? surface.Text->Width(prefix, NameSize, measuredFont) : 0.f;
        }
        const float overflow = std::max(0.f, advance + 14.f - tree.Slot(field).Width);
        const Point offset = { -overflow, 0.f };
        if (tree.GetTransform(field).Translation != offset)
        {
            tree.EditTransform(field).Translation = offset;
        }
        blink = std::fmod(blink + time.Delta, 1.6f);
        auto& cursor = tree.EditTransform(caret);
        cursor.Translation.X = advance - overflow;
        cursor.Opacity = interface::MenuTiming::HasAnimations() ? std::abs(blink / 0.8f - 1.f) : 1.f;
    }
}
