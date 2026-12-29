#include <foundry/input/controls/ActiveDevice.hpp>
#include <foundry/input/controls/Bindings.hpp>
#include <foundry/input/keyboard/KeyboardMapping.hpp>
#include <foundry/input/settings/KeyboardSettings.hpp>
#include <foundry/settings/Settings.hpp>
#include <runner/tests/Suite.hpp>

#include <cstdio>
#include <cstdlib>

namespace
{
    using namespace foundry::input;
    using namespace std::chrono_literals;
    using Pad = foundry::host::ControllerPad;
    using Event = foundry::host::ControllerEvent;
    using Kind = Event::Kind;

    /// @param valid Result of the check.
    /// @param message Broken input contract.
    void Check(bool valid, const char* message)
    {
        if (!valid)
        {
            std::fprintf(stderr, "input: %s\n", message);
            throw runner::tests::Failure{};
        }
    }

    /// Keyboard state consumed through the same service as the game.
    class Source final : public foundry::host::Input
    {
    public:
        KeyMask Down;
        std::uint32_t Mouse = 0;

        bool IsFocused() const noexcept override
        {
            return true;
        }

        bool IsKeyHeld(foundry::host::KeyPosition key) const noexcept override
        {
            return Down[key];
        }

        char32_t KeyCharacter(foundry::host::KeyPosition) const noexcept override
        {
            return 0;
        }

        std::uint32_t GetMouseButtons() const noexcept override
        {
            return Mouse;
        }

        foundry::host::MouseMotion TakeMouseMotion() noexcept override
        {
            return {};
        }

        void SetMouseCaptured(bool) noexcept override
        {
        }

        std::optional<std::array<float, 2>> GetPointer() const noexcept override
        {
            return {};
        }

        void SetCursorShown(bool) noexcept override
        {
        }

        bool SetCursorImage(std::string_view, float) noexcept override
        {
            return false;
        }

        void SetTextInput(bool) noexcept override
        {
        }

        std::optional<char32_t> TakeText() noexcept override
        {
            return {};
        }

        void SetControllerFilter(foundry::host::ControllerFilter*) noexcept override
        {
        }

        foundry::host::ControllerInfo Controller(std::uint32_t) const noexcept override
        {
            return {};
        }

        void SetMotionSensors(bool) noexcept override
        {
        }

        std::size_t TakeControllerEvents(std::span<Event>) noexcept override
        {
            return 0;
        }

        std::int64_t ControllerProperty(std::uint32_t, std::string_view) const noexcept override
        {
            return 0;
        }

        bool SendControllerEffect(std::uint32_t, std::span<const std::uint8_t>) noexcept override
        {
            return false;
        }
    };

    /// A captured modifier has one physical meaning even when the host has left and right codes.
    void Keyboard()
    {
        Source host;
        ActiveDevice device;
        DesktopKeys desktop(host, device);
        foundry::Settings settings("");
        KeyboardSettings options(settings);
        KeyboardMapping mapping(desktop, options, settings);
        constexpr auto Reload = KeyboardLayout::IndexOf("reload");
        constexpr auto Fire = KeyboardLayout::IndexOf("fire");
        constexpr auto Up = KeyboardLayout::IndexOf("weapon_up");
        Check(KeyChord::Parse("Ctrl+R+LMB").Size() == 3, "three inputs");
        for (auto name : { "Ctrl++R", "Alt+Alt", "Shift+LShift", "K+", "K+F+G+H", "A+bad" })
            Check(!KeyChord::Parse(name).Size(), "reject malformed combinations");
        KeyCapture capture;
        host.Down.set(keys::Enter);
        Check(!capture.Update(desktop.GetCombination()), "do not bind confirm");
        host.Down.reset();
        Check(!capture.Update(desktop.GetCombination()), "arm only on neutral");
        host.Down.set(keys::LeftShift);
        capture.Update(desktop.GetCombination());
        host.Mouse = 1;
        capture.Update(desktop.GetCombination());
        host.Down.reset();
        capture.Update(desktop.GetCombination());
        host.Mouse = 0;
        Check(capture.Update(desktop.GetCombination()) && capture.GetChord().Text() == "Shift+LMB", "capture keyboard and mouse");
        Check(mapping.ChangeChord(Reload, capture.GetChord(), 0), "change built-in action");
        Check(mapping.ChangeChord(Up, KeyChord::Parse("Alt+Q"), 0), "primary and alternate");
        Check(mapping.GetChord(Up, 1).Text() == "Wheel Up", "wheel alternative retained");
        KeyboardMapping restored(desktop, options, settings);
        Check(restored.GetChord(Reload, 0).Text() == "Shift+LMB", "persistent chord");
        BindingResolver resolver;
        Pad pad;
        auto now = Touchpad::Time();
        const auto step = [&](int ms)
        {
            now += std::chrono::milliseconds(ms);
            return resolver.Filter(&desktop, &restored, pad, nullptr, 0, true, now).Actions;
        };
        host.Mouse = 1;
        Check(!step(0), "wait for modifier on overlapping fire button");
        host.Down.set(keys::RightShift);
        Check(step(30) == (1u << Reload), "either shift and mouse owns both");
        host.Down.reset();
        Check(!step(8), "release cannot fire a shot");
        host.Mouse = 0;
        step(5);
        host.Mouse = 1;
        Check(!step(5), "second ambiguous press");
        host.Mouse = 0;
        Check(step(20) == (1u << Fire) && !step(10), "one pulse for a short solo tap");
        host.Mouse = 1;
        Check(!step(1) && step(65) == (1u << Fire) && step(10) == (1u << Fire), "ordinary hold works after grace");
        host.Mouse = 0;
        host.Down.set(keys::W);
        Check(step(1) == 1, "non-overlapping movement has no delay");
        host.Down.reset();
        ModAction mod(settings, "coop", "rescue", { "coop/rescue" });
        ModAction::SetKeys(0, KeyChord::Parse("Ctrl+Shift+LMB"));
        host.Mouse = 1;
        host.Down.set(keys::LeftControl).set(keys::RightShift);
        Check(mod.Sample(&desktop, 0).Desktop && !mod.Sample(nullptr, 0).Desktop && !mod.IsHeld(), "read a menu chord without claiming it or matching typed text");
        Check(!step(1) && mod.IsHeld() && mod.GetSources().Desktop && !mod.GetSources().Controller, "three-way mod beats overlapping title combo");
        host.Down.reset(keys::LeftControl);
        Check(!mod.Sample(&desktop, 0).Desktop, "a partial menu chord cannot trigger the action");
        Check(!step(1) && !mod.IsHeld(), "releasing a three-way chord does not activate a two-way chord");
        ModAction::Reset(true);
        Check(!ModAction::GetKeys(0).Size(), "restore mod default");
    }

    /// Check output routing, preserving pressure and the original permutation.
    void Controller()
    {
        ButtonCapture capture;
        const auto now = std::chrono::steady_clock::time_point();
        Check(!capture.Update(1, 1, false, now) && !capture.Update(1, 0, false, now), "ignore opening button");
        capture.Update(1, 2, false, now);
        capture.Update(1, 6, false, now);
        capture.Update(1, 4, false, now);
        Check(capture.Update(1, 0, false, now) && capture.GetButtons() == 6, "record peak press on release");
        capture = {};
        capture.Update(1, 0, false, now);
        capture.Update(1, 2, false, now);
        capture.Update(1, 2, false, now + std::chrono::seconds(1));
        Check(capture.Update(1, 0, false, now) && !capture.GetButtons(), "long back cancels");
        capture = {};
        capture.Update(1, 0, false, now);
        capture.Update(1, 5, false, now);
        Check(capture.Update(0, 0, false, now) && !capture.GetButtons(), "disconnect cancels capture");
        foundry::Settings settings("");
        settings.SetText("controller", "controller_layout", "1023456789abcdef");
        Bindings bindings(settings, {}, {});
        Check(bindings.GetButtons(0) == 2 && bindings.GetButtons(1) == 1, "legacy swaps retained");
        Check(bindings.Change(2, 3), "two buttons");
        Check(bindings.Change(3, ButtonBit(PadInput::Left)), "gesture assignment");
        Check(!bindings.Change(2, ButtonBit(PadInput::Up) | ButtonBit(PadInput::Left)), "impossible gesture pair");
        Bindings reload(settings, {}, {});
        Pad pad;
        pad.Analog[0] = 174;
        pad.Analog[1] = 90;
        reload.Filter(0, 2, nullptr, nullptr, pad, ButtonBit(PadInput::Left), true);
        Check(!pad.Analog[0] && !pad.Analog[1] && pad.Analog[2] == 90 && pad.Analog[3] == 255, "compound pressure and independent swipe");
        pad = {};
        pad.Analog[1] = 255;
        reload.Filter(0, 2, nullptr, nullptr, pad, 0, true);
        Check(!pad.Analog[0] && !pad.Analog[1] && !pad.Analog[2], "no stray press after release");
        pad = {};
        pad.Analog[7] = 21;
        reload.Filter(0, 2, nullptr, nullptr, pad, 0, true);
        Check(pad.Analog[7] == 21, "retain sub-threshold travel");
        pad = {};
        pad.Buttons = 9;
        reload.Filter(0, 2, nullptr, nullptr, pad, ButtonBit(PadInput::Left), false);
        Check(pad.Buttons == 9 && !pad.Analog[3], "menu consumes no gameplay binding");
        reload.Filter(0, 2, nullptr, nullptr, pad, ButtonBit(PadInput::Left), true);
        Check(!pad.Analog[3], "gesture used in a menu cannot leak into play");
        ModAction mod(settings, "coop", "regroup", { "coop/regroup" }, ButtonBit(14) | ButtonBit(15));
        Check(!mod.Sample(nullptr, ButtonBit(14)).Controller && mod.Sample(nullptr, ButtonBit(14) | ButtonBit(15)).Controller, "menu requires the full pad binding");
        pad = {};
        pad.Buttons = Pad::LeftThumb | Pad::RightThumb;
        reload.Filter(0, 2, nullptr, nullptr, pad, 0, true);
        Check(mod.IsHeld() && !pad.Buttons, "both sticks claim mod action");
        pad.Buttons = Pad::RightThumb;
        reload.Filter(0, 2, nullptr, nullptr, pad, 0, true);
        Check(!mod.IsHeld() && !pad.Buttons, "stick release cannot aim");
        ModAction::SetButtons(0, ButtonBit(PadInput::Tap) | ButtonBit(6));
        Check(!mod.Sample(nullptr, ButtonBit(14) | ButtonBit(15)).Controller && mod.Sample(nullptr, ButtonBit(PadInput::Tap) | ButtonBit(6)).Controller, "menu follows live gesture rebinding");
        pad = {};
        pad.Analog[6] = 140;
        reload.Filter(0, 2, nullptr, nullptr, pad, ButtonBit(PadInput::Tap), true);
        Check(mod.IsHeld() && !pad.Analog[6], "trigger plus gesture claimed");
        mod.SetActive(false);
        pad.Analog[6] = 140;
        reload.Filter(0, 2, nullptr, nullptr, pad, 0, true);
        Check(!pad.Analog[6] && !mod.IsHeld(), "release guard across deactivation");
        pad.Analog[6] = 140;
        reload.Filter(0, 3, nullptr, nullptr, pad, 0, true);
        Check(pad.Analog[6] == 140, "a new connection starts with clean buttons");
        mod.SetActive(true);
        Check(ModAction::GetID(0) == "coop/regroup", "shortcut IDs survive registration order changes");
        reload.SetGesture(2, ModAction::GetID(0));
        reload.SetGesture(1, "5");
        Bindings shortcuts(settings, {}, {});
        Check(shortcuts.GetGesture(2) == "coop/regroup" && shortcuts.HasDoubleTap(), "persist gestures");
        pad = {};
        shortcuts.Filter(0, 3, nullptr, nullptr, pad, ButtonBit(PadInput::DoubleTap), true);
        Check(pad.Analog[5] == 255, "additive title shortcut");
        pad = {};
        pad.Analog[5] = 192;
        shortcuts.Filter(0, 3, nullptr, nullptr, pad, ButtonBit(PadInput::Hold), true);
        Check(pad.Analog[5] == 192 && mod.IsHeld(), "physical button still works alongside hold");
        shortcuts.Filter(0, 3, nullptr, nullptr, pad, ButtonBit(PadInput::Hold), true);
        Check(mod.IsHeld() && !mod.GetSources().Desktop && mod.GetSources().Controller, "hold stays active on the controller");
        shortcuts.Filter(0, 3, nullptr, nullptr, pad, 0, true);
        Check(!mod.IsHeld(), "end of hold");
        shortcuts.Change(4, ButtonBit(PadInput::Hold));
        for (int i = 0; i < 3; ++i)
        {
            pad = {};
            shortcuts.Filter(0, 3, nullptr, nullptr, pad, ButtonBit(PadInput::Hold), true);
            Check(!mod.IsHeld() && pad.Analog[4] == 255, "direct binding wins over shortcut every poll");
        }
        shortcuts.ResetGestures();
        Check(!shortcuts.HasDoubleTap() && shortcuts.GetGesture(2).empty(), "independent touchpad reset");
        shortcuts.Change(7, ButtonBit(PadInput::Tap));
        shortcuts.Change(15, ButtonBit(6) | ButtonBit(4));
        const auto triggers = shortcuts.GetTriggerLayout();
        Check(triggers.Keys[7] == '-' && triggers.Keys[15] == '6', "actuate physical triggers only");
        reload.Reset();
        Check(reload.GetButtons(3) == 8 && reload.GetLayout().IsOriginal(), "reset drops overrides");
    }

    /// Replay touch reports with deterministic time, including multiple reports in a poll.
    void GesturesTest()
    {
        Touchpad touch;
        auto now = Touchpad::Time();
        const auto send = [&](int ms, float x, float y, bool down, bool up = false, int finger = 0)
        {
            now = Touchpad::Time() + std::chrono::milliseconds(ms);
            touch.Receive({ .Type = up ? Kind::ReleaseTouch : Kind::Touch, .Device = 1, .Value = finger, .Down = down, .Reading = { x, y, 1 }, .Nanoseconds = 1 + 1'000'000ULL * static_cast<unsigned>(ms) }, now);
        };
        const auto sample = [&](int ms, bool wait = true)
        {
            return touch.Sample(Touchpad::Time() + std::chrono::milliseconds(ms), wait);
        };
        send(0, .5f, .5f, true);
        send(80, .5f, .5f, false, true);
        Check(!sample(100) && sample(350) == ButtonBit(PadInput::Tap) && !sample(460), "delayed tap fires once");
        send(500, .5f, .5f, true);
        send(560, .5f, .5f, false, true);
        Check(sample(560, false) == ButtonBit(PadInput::Tap), "immediate tap without a double binding");
        send(700, .5f, .5f, true);
        send(750, .5f, .5f, false, true);
        send(850, .5f, .5f, true);
        send(920, .5f, .5f, false, true);
        Check(sample(930) == ButtonBit(PadInput::DoubleTap) && !sample(1300), "double tap suppresses single");
        send(1400, .5f, .5f, true);
        Check(!sample(1720) && sample(1890) == ButtonBit(PadInput::Hold), "hold threshold");
        send(1920, .5f, .5f, false, true);
        Check(!sample(1930), "hold releases without tap");
        send(2000, .45f, .4f, true);
        send(2010, .55f, .4f, true, false, 1);
        send(2050, .45f, .4f, false, true);
        send(2070, .55f, .4f, false, true, 1);
        Check(sample(2080) == ButtonBit(PadInput::Pair), "two-finger tap");
        int start = 2300;
        for (auto direction : { PadInput::Up, PadInput::Down, PadInput::Left, PadInput::Right })
        {
            float x = .5f, y = .5f;
            if (direction == PadInput::Up || direction == PadInput::Down)
                y += direction == PadInput::Up ? -.4f : .4f;
            else
                x += direction == PadInput::Left ? -.4f : .4f;
            send(start, .5f, .5f, true);
            send(start + 12, x, y, false);
            send(start + 40, x, y, false, true);
            Check(sample(start + 51) == ButtonBit(direction), "swipe direction");
            Check(!sample(start + 150), "stroke terminates");
            start += 250;
        }
        send(start, .5f, .5f, true);
        touch.Receive({ .Type = Kind::ExtraButton, .Value = Event::Touchpad, .Down = true }, now);
        send(start + 45, .5f, .5f, false, true);
        Check(sample(start + 80) == ButtonBit(PadInput::Click), "surface click owns the contact");
        touch.Receive({ .Type = Kind::ExtraButton, .Value = Event::Touchpad }, now);
        Check(!sample(start + 400), "no phantom tap after click");
        ActiveDevice device;
        device.Gamepad({ .Type = Kind::Touch, .Device = 7, .Value = 0, .Down = true, .Reading = { .2f, .3f, 1 } });
        device.Gamepad({ .Type = Kind::Touch, .Device = 7, .Value = 0, .Reading = { .7f, .3f, 1 } });
        Check(!device.Extra(8, true, true) && device.Extra(7, true, true) == ButtonBit(PadInput::Right), "isolate devices");
        device.Gamepad({ .Type = Kind::Removed, .Device = 7 });
        Check(!device.Extra(7, true, true), "disconnect forgets contacts");
    }
}

/// @return Success when all input paths agree.
static int Run()
{
    Keyboard();
    Controller();
    GesturesTest();
    return EXIT_SUCCESS;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
