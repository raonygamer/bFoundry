#include <foundry/ui/screens/InputScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/i18n/Message.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/options/GameOptions.hpp>
#include <foundry/ui/options/OptionEvents.hpp>
#include <foundry/ui/options/SharedPages.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using black::MenuInput;
        using controls::InputPage;
        using controls::InputRow;
        using controls::InputTab;
        using controls::InputTarget;
        using input::ButtonBit;
        using input::GamepadLayout;
        using input::KeyboardLayout;
        using input::PadInput;
        using interface::ControllerArtwork;
        using options::OptionCaption;
        using options::OptionCommand;
        using options::OptionMenus;
        using options::OptionPage;

        constexpr float FadeMilliseconds = 180.f;                                                                                              ///< Short fade between native movie and controls.
        constexpr auto FirstGesture = static_cast<unsigned>(PadInput::Tap);                                                                    ///< Index of the first touchpad gesture.
        constexpr std::array Gestures = { "tap", "double_tap", "hold", "swipe_up", "swipe_down", "swipe_left", "swipe_right", "two_fingers" }; ///< Touchpad order.
        static_assert(FirstGesture + Gestures.size() == static_cast<unsigned>(PadInput::Count));

        /// @param key Local name in the input table.
        /// @return Translated uppercase label.
        std::string Caption(std::string_view key)
        {
            return OptionCaption("foundry-input/" + std::string(key));
        }

        /// @param current Current position.
        /// @param count Number of entries.
        /// @param direction Move left or right by one.
        /// @return Adjacent entry with wrapping.
        std::size_t Step(std::size_t current, std::size_t count, int direction)
        {
            if (!count)
                return 0;
            return (current + (direction > 0 ? 1 : count - 1)) % count;
        }
    }

    std::unique_ptr<PageScene> InputScene::Make(OptionMenus menu, bool movie, OptionPage& page)
    {
        auto& features = GetRuntime().GetFeatures();
        if (!features.GetInputMenus() || !features.GetControls())
            return {};
        auto result = std::unique_ptr<InputScene>(new InputScene(menu, movie, *features.GetControls(), *features.GetInputMenus()));
        if (!result->navigator.Open(&page))
            return {};
        result->Settings();
        result->Refresh();
        return result;
    }

    InputScene::InputScene(OptionMenus parent, bool native, input::Controls& service, input::InputMenus& model) :
        menu(parent),
        movie(native),
        devices(service),
        editor(model),
        view(GetNodes()),
        navigator(GetRuntime().GetOptions())
    {
        if (!devices.GetDevice().IsKeyboardActive() && devices.GetPorts().GetActiveController().Device)
            tab = InputTab::Controller;
    }

    InputScene::~InputScene()
    {
        if (mode == Mode::Capture)
            devices.GetWindow().SetInputReserved(false);
    }

    std::size_t& InputScene::Selection()
    {
        return mode == Mode::Picker ? picker : selections[static_cast<unsigned>(tab)];
    }

    std::size_t InputScene::Count() const
    {
        if (mode == Mode::Picker)
            return editor.Count(false) + 1;
        if (tab == InputTab::Setup)
            return rows.size();
        if (tab == InputTab::Touchpad)
            return Gestures.size();
        return editor.Count(tab == InputTab::Keyboard);
    }

    bool InputScene::HasAlternate() const
    {
        return tab == InputTab::Keyboard && selections[0] < KeyboardLayout::ActionCount;
    }

    void InputScene::Settings()
    {
        rows.clear();
        auto* page = navigator.GetPage();
        if (!page)
            return;
        const auto visible = [&](std::size_t i)
        {
            return i < page->Rows.size() && page->Rows[i].IsVisible(menu);
        };
        for (std::size_t i = 0; i < page->Rows.size(); ++i)
            if (visible(i))
                rows.push_back(i);
        auto& focus = selections[static_cast<unsigned>(InputTab::Setup)];
        OptionPageBuilding event(menu, *page, rows, focus);
        GetRuntime().GetEvents().Publish(event);
        std::erase_if(rows, [&](auto i)
        {
            return !visible(i);
        });
        focus = rows.empty() ? 0 : std::min(event.Focus, rows.size() - 1);
    }

    InputRow InputScene::Describe(std::size_t row)
    {
        InputRow item;
        if (mode == Mode::Picker)
        {
            item.Label = row ? OptionCaption(editor.Label(false, row - 1)) : OptionCaption("foundry-i18n/unbound");
            if (row)
                item.Primary = ControllerArtwork::Combination(family, editor.Buttons(row - 1));
            return item;
        }
        if (tab == InputTab::Setup)
        {
            const auto* page = navigator.GetPage();
            if (!page || rows[row] >= page->Rows.size())
                return item;
            const auto& option = page->Rows[rows[row]];
            item.Label = OptionCaption(option.GetLabel());
            item.Primary = option.GetLinked() ? ">" : GetRuntime().GetTexts().Caption(option.GetValue(), true);
            item.Enabled = option.IsAvailable();
            item.Adjustable = option.CanStep();
            return item;
        }
        if (tab == InputTab::Touchpad)
        {
            item.Label = Caption(Gestures[row]);
            const auto target = editor.GetGesture(row);
            item.Primary = target ? OptionCaption(editor.Label(false, *target)) : OptionCaption("foundry-i18n/unbound");
            item.Adjustable = true;
            return item;
        }
        const bool keyboard = tab == InputTab::Keyboard;
        item.Label = OptionCaption(editor.Label(keyboard, row));
        const bool changing = row == Selection() && (mode == Mode::Capture || mode == Mode::Conflict);
        if (keyboard)
        {
            const auto text = [&](unsigned column)
            {
                const bool taking = changing && slot == column;
                const auto assignment = taking ? chord : editor.Keys(row, column);
                if (!assignment.Size())
                    return std::string(taking ? "..." : "-");
                return i18n::Message::Upper(assignment.Text(&devices.GetKeys()));
            };
            item.Primary = text(0);
            item.TwoSlots = row < KeyboardLayout::ActionCount;
            if (item.TwoSlots)
                item.Alternate = text(1);
        }
        else
        {
            const auto mask = changing ? candidate : editor.Buttons(row);
            item.Primary = mask ? ControllerArtwork::Combination(family, mask) : (changing ? "..." : "-");
        }
        return item;
    }

    std::string InputScene::Hint()
    {
        if (!notice.empty())
            return notice;
        if (mode == Mode::Capture)
            return Caption(tab == InputTab::Keyboard ? "capture_keys" : "capture_buttons");
        if (mode == Mode::Defaults)
            return Caption("confirm_defaults");
        if (mode == Mode::Conflict)
        {
            const bool swap = !gestureConflict && tab == InputTab::Controller && conflict < GamepadLayout::Count && Selection() < GamepadLayout::Count;
            return Caption(swap ? "swap_with" : "replace_from") + " " + OptionCaption(editor.Label(tab == InputTab::Keyboard, conflict)) + "?";
        }
        if (mode == Mode::Picker)
            return Caption("shortcut_help");
        if (tab == InputTab::Touchpad)
            return gesture ? Caption("detected") + "  " + Caption(Gestures[std::countr_zero(gesture) - FirstGesture]) : Caption("shortcut_help");
        if (tab == InputTab::Keyboard)
            return Caption("keyboard_help");
        if (tab == InputTab::Controller)
            return Caption("controller_help");
        if (const auto* page = navigator.GetPage(); page && Selection() < rows.size() && rows[Selection()] < page->Rows.size())
        {
            const auto key = page->Rows[rows[Selection()]].GetLabel() + "/help";
            if (const auto help = GetRuntime().GetTexts().Caption(key, true); help != key && help != i18n::Message::Upper(key))
                return help;
        }
        return {};
    }

    void InputScene::Prompts(const OptionPage* page)
    {
        const bool confirm = mode == Mode::Defaults || mode == Mode::Conflict;
        view.Prompt(0, "K:ESCAPE", 1, OptionCaption("$FE_BACK"));
        const bool bind = mode == Mode::List && (tab == InputTab::Controller || tab == InputTab::Keyboard);
        const auto accept = bind ? Caption("bind") : OptionCaption("$FE_CONFIRM");
        view.Prompt(1, "K:ENTER", 0, mode == Mode::Capture ? "" : accept);
        const auto* shortcuts = GetRuntime().GetFeatures().GetOptionPrompts();
        for (unsigned i = 0; i < 2; ++i)
        {
            auto key = std::string(i == 0 ? "K:DELETE" : "K:R");
            int button = i == 0 ? 2 : 3;
            std::string label;
            if (mode == Mode::List && page && shortcuts)
            {
                const auto& action = page->Actions[i];
                const auto command = static_cast<OptionCommand>(i);
                const bool detail = !i && Selection() < rows.size() && rows[Selection()] < page->Rows.size() && page->Rows[rows[Selection()]].GetDetails();
                if (detail || (action.Run && (!action.Enabled || action.Enabled())))
                {
                    key = shortcuts->Key(command);
                    button = shortcuts->Button(command);
                    label = OptionCaption(detail ? "foundry-i18n/settings" : action.Label);
                }
            }
            else if (!confirm && mode == Mode::List && tab != InputTab::Setup)
                label = Caption(i ? "restore_defaults" : "clear");
            view.Prompt(2 + i, std::move(key), button, std::move(label));
        }
    }

    void InputScene::Refresh()
    {
        family = devices.GetArtwork().GetFamily();
        language = GetRuntime().GetTexts().GetRevision();
        InputPage page;
        page.Tab = tab;
        page.Count = Count();
        page.Selected = Selection() = page.Count ? std::min(Selection(), page.Count - 1) : 0;
        if (!HasAlternate())
            slot = 0;
        first = std::clamp(first, page.Selected + 1 > InputPage::Capacity ? page.Selected + 1 - InputPage::Capacity : 0, page.Selected);
        first = std::min(first, page.Count > InputPage::Capacity ? page.Count - InputPage::Capacity : 0);
        page.First = first;
        page.Alternate = slot == 1;
        page.Split = tab == InputTab::Keyboard;
        page.Alert = !notice.empty() || mode != Mode::List || gesture;
        page.Hint = Hint();
        const auto* settings = tab == InputTab::Setup ? navigator.GetPage() : nullptr;
        if (mode == Mode::Picker)
            page.Heading = Caption(Gestures[selections[static_cast<unsigned>(InputTab::Touchpad)]]);
        else if (settings)
            page.Heading = path.empty() ? Caption("settings") : OptionCaption(settings->Title);
        else
            page.Heading = Caption(tab == InputTab::Touchpad ? "gesture" : "action");
        if (page.Split)
            page.Value = Caption("primary");
        else if (settings)
            page.Value = Caption("value");
        else
            page.Value = Caption(tab == InputTab::Touchpad && mode != Mode::Picker ? "action" : "binding");
        for (std::size_t i = 0; i < page.Rows.size() && i + first < page.Count; ++i)
            page.Rows[i] = Describe(i + first);
        view.Show(page);
        Prompts(settings);
    }

    std::array<bool, 4> InputScene::Pressed()
    {
        std::array<bool, 4> down = {};
        if (const auto* commands = GetRuntime().GetFeatures().GetOptionPrompts())
        {
            down[0] = commands->Held("Q", 5);
            down[1] = commands->Held("E", 4);
            down[2] = tab == InputTab::Setup ? commands->Held(OptionCommand::Apply) : commands->Held("Delete", 2);
            down[3] = tab == InputTab::Setup ? commands->Held(OptionCommand::Defaults) : commands->Held("R", 3);
        }
        for (std::size_t i = 0; i < down.size(); ++i)
        {
            const bool pressed = down[i] && !held[i];
            held[i] = down[i];
            down[i] = pressed;
        }
        return down;
    }

    void InputScene::Switch(InputTab next)
    {
        if (next == tab || mode != Mode::List)
            return;
        while (!path.empty())
        {
            navigator.Back();
            selections[static_cast<unsigned>(InputTab::Setup)] = path.back();
            path.pop_back();
        }
        tab = next;
        first = 0;
        gesture = 0;
        notice.clear();
        Settings();
        Pressed();
        Play(FrontEnd::Sound::Scroll);
        Refresh();
    }

    void InputScene::Move(int delta)
    {
        if (Count() < 2)
            return;
        notice.clear();
        Selection() = Step(Selection(), Count(), delta);
        Play(FrontEnd::Sound::Scroll);
        Refresh();
    }

    void InputScene::Feedback(bool accepted)
    {
        Play(accepted ? FrontEnd::Sound::Proceed : FrontEnd::Sound::Cancel);
        Refresh();
    }

    void InputScene::Assign(bool replace)
    {
        const bool keyboard = tab == InputTab::Keyboard;
        const auto selected = Selection();
        const bool swap = !keyboard && selected < GamepadLayout::Count;
        if (!replace)
        {
            if (keyboard ? editor.Keys(selected, slot).Mask() == chord.Mask() : editor.Buttons(selected) == candidate)
            {
                Feedback(true);
                return;
            }
            gestureConflict = false;
            if (!keyboard && std::has_single_bit(candidate) && (candidate & input::Gestures))
            {
                if (const auto target = editor.GetGesture(std::countr_zero(candidate) - FirstGesture))
                {
                    gestureConflict = true;
                    conflict = *target;
                    mode = Mode::Conflict;
                    Refresh();
                    return;
                }
            }
            for (std::size_t i = 0; i < editor.Count(keyboard); ++i)
            {
                if (i == selected)
                    continue;
                const unsigned slots = keyboard && i < KeyboardLayout::ActionCount ? 2 : 1;
                for (unsigned j = 0; j < slots; ++j)
                {
                    if (keyboard ? editor.Keys(i, j).Mask() != chord.Mask() : editor.Buttons(i) != candidate)
                        continue;
                    mode = Mode::Conflict;
                    conflict = i;
                    occupied = j;
                    Refresh();
                    return;
                }
            }
        }
        const bool accepted = keyboard ? editor.SetKeys(selected, slot, chord) : editor.SetButtons(selected, candidate);
        if (accepted && replace)
        {
            if (keyboard)
                editor.SetKeys(conflict, occupied, {});
            else if (gestureConflict)
                editor.SetGesture(std::countr_zero(candidate) - FirstGesture, std::nullopt);
            else if (!swap || conflict >= GamepadLayout::Count)
                editor.SetButtons(conflict, 0);
        }
        if (!accepted)
            notice = Caption("invalid");
        mode = Mode::List;
        Feedback(accepted);
    }

    void InputScene::Capture()
    {
        const auto now = std::chrono::steady_clock::now();
        const bool keyboard = tab == InputTab::Keyboard;
        const auto previous = chord.Parts;
        const auto mask = candidate;
        const auto pad = devices.GetPorts().GetActiveController();
        bool done = !devices.GetInput().IsFocused();
        if (!done && keyboard)
        {
            auto down = devices.GetKeys().GetCombination();
            if (devices.GetPorts().Held(1))
                down.set(input::keys::Escape);
            done = keys.Update(down);
        }
        else if (!done)
        {
            done = buttons.Update(pad.Device, devices.GetPorts().GetPressedButtons(), devices.GetKeys().Held(input::keys::Escape), now);
        }
        chord = keys.GetChord();
        candidate = buttons.GetButtons();
        if (!done)
        {
            if (mask != candidate || previous != chord.Parts)
                Refresh();
            return;
        }
        devices.GetWindow().SetInputReserved(false);
        mode = Mode::List;
        if (keys.Overflow() || buttons.Invalid())
            notice = Caption("invalid");
        if (devices.GetInput().IsFocused() && (chord.Size() || candidate))
            Assign(false);
        else
            Feedback(false);
    }

    void InputScene::Edit(int direction)
    {
        notice.clear();
        if (mode == Mode::Defaults)
        {
            if (tab == InputTab::Touchpad)
                devices.GetBindings().ResetGestures();
            else
                editor.Reset(tab == InputTab::Keyboard);
            mode = Mode::List;
            Feedback(true);
            return;
        }
        if (mode == Mode::Conflict)
        {
            Assign(true);
            return;
        }
        if (mode == Mode::Picker)
        {
            mode = Mode::List;
            first = 0;
            editor.SetGesture(Selection(), picker ? std::optional(picker - 1) : std::nullopt);
            Feedback(true);
            return;
        }
        if (!Count())
            return;
        const auto row = Selection();
        if (tab == InputTab::Setup)
        {
            auto* page = navigator.GetPage();
            if (!page || rows[row] >= page->Rows.size())
                return;
            const auto& option = page->Rows[rows[row]];
            const bool nativeSound = option.PlaysChangeSound && (direction || !option.GetLinked());
            const bool changed = navigator.Change(rows[row], direction);
            if (changed && navigator.GetPage() != page)
            {
                path.push_back(row);
                Selection() = first = 0;
                Settings();
            }
            if (!changed)
                Play(FrontEnd::Sound::Cancel);
            else if (!nativeSound)
                Play(direction ? FrontEnd::Sound::Scroll : FrontEnd::Sound::Proceed);
            Refresh();
            return;
        }
        if (tab == InputTab::Touchpad)
        {
            const auto mask = ButtonBit(static_cast<int>(FirstGesture + row));
            for (std::size_t i = 0; i < editor.Count(false); ++i)
            {
                if (editor.Buttons(i) == mask)
                {
                    notice = Caption("bound_on_controller") + "  " + OptionCaption(editor.Label(false, i));
                    Feedback(false);
                    return;
                }
            }
            const auto target = editor.GetGesture(row);
            picker = target ? *target + 1 : 0;
            if (direction)
            {
                picker = Step(picker, editor.Count(false) + 1, direction);
                editor.SetGesture(row, picker ? std::optional(picker - 1) : std::nullopt);
                Play(FrontEnd::Sound::Scroll);
            }
            else
            {
                mode = Mode::Picker;
                first = 0;
                Play(FrontEnd::Sound::Proceed);
            }
        }
        else if (direction)
        {
            if (HasAlternate())
            {
                slot = 1 - slot;
                Play(FrontEnd::Sound::Scroll);
            }
        }
        else
        {
            keys = {};
            buttons = {};
            candidate = 0;
            chord = {};
            mode = Mode::Capture;
            devices.GetWindow().SetInputReserved(true);
            Play(FrontEnd::Sound::Proceed);
        }
        Refresh();
    }

    void InputScene::Shortcut(OptionCommand command)
    {
        notice.clear();
        if (tab == InputTab::Setup)
        {
            auto* page = navigator.GetPage();
            if (!page || !Count() || rows[Selection()] >= page->Rows.size())
                return;
            auto* detail = page->Rows[rows[Selection()]].GetDetails();
            const bool opened = command == OptionCommand::Apply && detail && navigator.Open(detail);
            if (opened)
            {
                path.push_back(Selection());
                Selection() = first = 0;
                Settings();
            }
            Feedback(opened || navigator.Run(command));
            return;
        }
        if (command == OptionCommand::Defaults)
        {
            mode = Mode::Defaults;
            Refresh();
            return;
        }
        if (tab == InputTab::Touchpad)
            editor.SetGesture(Selection(), std::nullopt);
        else if (tab == InputTab::Keyboard)
            editor.SetKeys(Selection(), slot, {});
        else
            editor.SetButtons(Selection(), 0);
        Feedback(true);
    }

    void InputScene::Back(FrontEnd& frontEnd)
    {
        notice.clear();
        if (mode != Mode::List)
        {
            mode = Mode::List;
            Feedback(false);
        }
        else if (!path.empty())
        {
            navigator.Back();
            Selection() = path.back();
            path.pop_back();
            Settings();
            Play(FrontEnd::Sound::ScBack);
            Refresh();
        }
        else if (movie)
            frontEnd.Open("OptionsMenuXbox");
        else
            Follow(OptionsMenuScene::Make(menu, options::pages::Input.ID));
    }

    MenuInput InputScene::PointAt(const Pointer& mouse, std::array<bool, 4>& shortcuts)
    {
        std::size_t index = 0;
        const auto target = view.TargetAt(mouse.Position, index);
        if (mouse.Clicked && target == InputTarget::Back)
            return MenuInput::Back;
        if (mouse.Clicked && target == InputTarget::Select)
            return MenuInput::Confirm;
        if (mode == Mode::Conflict || mode == Mode::Defaults)
            return MenuInput::None;
        if (mouse.Wheel)
            return mouse.Wheel > 0 ? MenuInput::Up : MenuInput::Down;
        if ((target == InputTarget::Row || target == InputTarget::Alternate) && index < Count())
        {
            const auto next = target == InputTarget::Alternate ? 1u : 0u;
            if (Selection() != index || slot != next)
            {
                Selection() = index;
                slot = next;
                notice.clear();
                Refresh();
            }
            return mouse.Clicked ? MenuInput::Confirm : MenuInput::None;
        }
        if (mode == Mode::List && mouse.Clicked)
        {
            if (target == InputTarget::Tab)
                Switch(static_cast<InputTab>(index));
            shortcuts[0] = target == InputTarget::Previous;
            shortcuts[1] = target == InputTarget::Next;
            shortcuts[2] = target == InputTarget::Clear;
            shortcuts[3] = target == InputTarget::Reset;
        }
        return MenuInput::None;
    }

    void InputScene::Prepare(FrontEnd&)
    {
        Pressed();
        opacity = interface::MenuTiming::HasAnimations() ? 0.f : 1.f;
        GetNodes().EditTransform(GetNodes().GetRoot()).Opacity = opacity;
        Play(FrontEnd::Sound::Expand);
    }

    void InputScene::Update(const scene::FrameTime& time, scene::SceneInput& input)
    {
        if (!leaving && mode != Mode::Capture && opacity > 0.f)
            SamplePointer(input);
        const float step = interface::MenuTiming::HasAnimations() ? MovieMilliseconds(time.Delta) / FadeMilliseconds : 1.f;
        const float next = std::clamp(opacity + (leaving ? -step : step), 0.f, 1.f);
        if (opacity != next)
            GetNodes().EditTransform(GetNodes().GetRoot()).Opacity = opacity = next;
        view.Fit();
    }

    bool InputScene::Release()
    {
        leaving = true;
        if (mode == Mode::Capture)
        {
            mode = Mode::List;
            devices.GetWindow().SetInputReserved(false);
        }
        navigator.Close();
        Play(FrontEnd::Sound::Collapse);
        return interface::MenuTiming::HasAnimations() && opacity > 0.f;
    }

    bool InputScene::IsPlayedOut() const
    {
        return leaving && opacity <= 0.f;
    }

    void InputScene::FrontEndUpdate(FrontEnd& frontEnd)
    {
        if (leaving || !frontEnd.GetRequested().empty() || frontEnd.PageState != FrontEnd::RunningPage)
            return;
        auto shortcuts = Pressed();
        const auto mouse = TakePointer();
        if (mode == Mode::Capture)
        {
            Capture();
            return;
        }
        input::ButtonMask touch = 0;
        if (tab == InputTab::Touchpad && mode == Mode::List)
        {
            const auto now = std::chrono::steady_clock::now();
            touch = devices.GetPorts().GetPressedButtons() & input::Gestures;
            if (touch)
                showGestureUntil = now + std::chrono::milliseconds(800);
            else if (now < showGestureUntil)
                touch = gesture;
        }
        if (language != GetRuntime().GetTexts().GetRevision() || family != devices.GetArtwork().GetFamily() || gesture != touch)
        {
            gesture = touch;
            Refresh();
        }
        auto command = frontEnd.Input;
        if (mouse && command == MenuInput::None && std::ranges::none_of(shortcuts, std::identity{}))
            command = PointAt(*mouse, shortcuts);
        if (tab == InputTab::Setup && mode == Mode::List && Selection() < rows.size() && navigator.Command(rows[Selection()], command))
        {
            Refresh();
            return;
        }
        if (command == MenuInput::Back)
        {
            Back(frontEnd);
            return;
        }
        if (mode == Mode::Conflict || mode == Mode::Defaults)
        {
            if (command == MenuInput::Confirm)
                Edit(0);
            return;
        }
        if (mode == Mode::List && (shortcuts[0] || shortcuts[1]))
            Switch(static_cast<InputTab>(Step(static_cast<unsigned>(tab), static_cast<unsigned>(InputTab::Count), shortcuts[0] ? -1 : 1)));
        else if (mode == Mode::List && (shortcuts[2] || shortcuts[3]))
            Shortcut(shortcuts[2] ? OptionCommand::Apply : OptionCommand::Defaults);
        else if (command == MenuInput::Up || command == MenuInput::Down)
            Move(command == MenuInput::Up ? -1 : 1);
        else if (command == MenuInput::Confirm)
            Edit(0);
        else if (mode != Mode::Picker && (command == MenuInput::Left || command == MenuInput::Right))
            Edit(command == MenuInput::Left ? -1 : 1);
    }
}
