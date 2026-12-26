#include <foundry/input/desktop/DesktopWindow.hpp>

#include <foundry/input/controls/ActiveDevice.hpp>
#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/input/keyboard/KeyboardPad.hpp>

#include <foundry/host/Input.hpp>

#include <utility>

namespace foundry::input
{
    namespace
    {
        /// Timeout for relative mouse and menu modes.
        /// @note The camera takes motion on each update and menus refresh their mode each frame, so either
        ///       request lapses when its updates stop.
        constexpr std::chrono::milliseconds RelativeTimeout = std::chrono::milliseconds(250);
    }

    DesktopWindow::DesktopWindow(foundry::host::Input& hostInput, ActiveDevice& activeDevice, DesktopKeys& desktopKeys, KeyboardPad& keyboardPad) noexcept :
        input(hostInput),
        device(activeDevice),
        keys(desktopKeys),
        pad(keyboardPad)
    {
    }

    DesktopWindow::~DesktopWindow()
    {
        input.SetMouseCaptured(false);
        input.SetCursorShown(true);
        input.SetTextInput(false);
    }

    bool DesktopWindow::IsRelativeMode() const noexcept
    {
        const Clock::rep previous = lastRelative.load(std::memory_order_relaxed);
        return previous != 0 && Clock::now().time_since_epoch().count() - previous < std::chrono::duration_cast<Clock::duration>(RelativeTimeout).count();
    }

    bool DesktopWindow::IsMenu() const noexcept
    {
        const Clock::rep previous = lastMenu.load(std::memory_order_relaxed);
        return sceneCapture.load(std::memory_order_relaxed) || (previous != 0 && Clock::now().time_since_epoch().count() - previous < std::chrono::duration_cast<Clock::duration>(RelativeTimeout).count());
    }

    bool DesktopWindow::IsActive() const noexcept
    {
        return input.IsFocused();
    }

    void DesktopWindow::Poll()
    {
        std::scoped_lock lock(mutex);
        if (!input.IsFocused())
        {
            if (focused)
            {
                Release();
            }
            focused = false;
            static_cast<void>(input.TakeMouseMotion());
            ApplyCursor();
            return;
        }
        focused = true;
        const std::uint32_t pressedButtons = input.GetMouseButtons();
        const foundry::host::MouseMotion motion = input.TakeMouseMotion();
        const PointerPacket packet = { .Down = pressedButtons & ~buttons, .Up = buttons & ~pressedButtons, .MotionOrWheel = motion.X != 0.f || motion.Y != 0.f || motion.Wheel != 0 };
        buttons = pressedButtons;
        if ((packet.Down != 0 || packet.Up != 0 || packet.MotionOrWheel) && device.Pointer(packet))
        {
            keys.TurnWheel(motion.Wheel);
            device.Desktop();
            if (IsMenu() || !IsRelativeMode())
            {
                if (motion.Wheel != 0 && !IsInputReserved())
                {
                    wheel.fetch_add(motion.Wheel, std::memory_order_relaxed);
                }
            }
            else
            {
                motionX += motion.X;
                motionY += motion.Y;
            }
        }
        ApplyCursor();
    }

    void DesktopWindow::Release()
    {
        ResetMotion();
        buttons = 0;
        pad.Suspend();
        while (input.TakeText())
        {
        }
    }

    void DesktopWindow::ApplyCursor()
    {
        const bool absolute = IsMenu();
        input.SetMouseCaptured(IsActive() && !absolute && IsRelativeMode());
        input.SetCursorShown(absolute && (sceneCursor || device.IsKeyboardActive()));
    }

    PortContext DesktopWindow::Context(std::uint32_t port) const
    {
        return { .Port = port, .Menu = IsMenu(), .RelativePointer = IsRelativeMode(), .TextEntry = IsTextEntry(), .DesktopAvailable = port == 0 && IsActive() };
    }

    void DesktopWindow::SetMenu(bool inMenu, bool scene)
    {
        std::scoped_lock lock(mutex);
        const bool was = IsMenu();
        scenePage = inMenu && scene;
        lastMenu.store(inMenu ? Clock::now().time_since_epoch().count() : 0, std::memory_order_relaxed);
        if (was != IsMenu())
        {
            ResetMotion();
            ApplyCursor();
        }
    }

    void DesktopWindow::SetSceneCapture(bool captured, bool show)
    {
        std::scoped_lock lock(mutex);
        if (sceneCapture.exchange(captured, std::memory_order_relaxed) != captured)
        {
            ResetMotion();
        }
        sceneCursor = captured && show;
        ApplyCursor();
    }

    void DesktopWindow::ResetMotion()
    {
        lastRelative.store(0, std::memory_order_relaxed);
        motionX = 0.f;
        motionY = 0.f;
        divertedX = 0.f;
        divertedY = 0.f;
        wheel.store(0, std::memory_order_relaxed);
        static_cast<void>(input.TakeMouseMotion());
    }

    std::optional<std::pair<float, float>> DesktopWindow::Take()
    {
        std::scoped_lock lock(mutex);
        if (IsMenu() || !IsActive())
        {
            return std::nullopt;
        }
        const Clock::rep now = Clock::now().time_since_epoch().count();
        const Clock::rep previous = lastRelative.exchange(now, std::memory_order_relaxed);
        const float x = std::exchange(motionX, 0.f);
        const float y = std::exchange(motionY, 0.f);
        const bool recent = previous != 0 && now - previous < std::chrono::duration_cast<Clock::duration>(RelativeTimeout).count();
        if (!recent || (x == 0.f && y == 0.f))
        {
            return std::nullopt;
        }
        if (diverted.load(std::memory_order_relaxed))
        {
            divertedX += x;
            divertedY += y;
            return std::nullopt;
        }
        return std::pair{ x, y };
    }

    void DesktopWindow::SetDiverted(bool divert)
    {
        std::scoped_lock lock(mutex);
        if (diverted.exchange(divert, std::memory_order_relaxed) != divert)
        {
            divertedX = 0.f;
            divertedY = 0.f;
        }
    }

    std::pair<float, float> DesktopWindow::TakeDiverted()
    {
        std::scoped_lock lock(mutex);
        return { std::exchange(divertedX, 0.f), std::exchange(divertedY, 0.f) };
    }

    std::optional<std::array<float, 2>> DesktopWindow::Visible(bool& down) const
    {
        if (!IsMenu() || !device.IsKeyboardActive() || IsInputReserved() || !IsActive())
        {
            return std::nullopt;
        }
        down = keys.Held(keys::LeftButton);
        return input.GetPointer();
    }

    bool DesktopWindow::IsLeftMouseHeld() const
    {
        return IsActive() && keys.Held(keys::LeftButton) && pad.IsReady();
    }

    void DesktopWindow::SetTextEntry(bool on)
    {
        if (text.exchange(on, std::memory_order_relaxed) != on)
        {
            input.SetTextInput(on);
        }
    }

    std::optional<char32_t> DesktopWindow::TakeText()
    {
        return IsTextEntry() && IsActive() ? input.TakeText() : std::nullopt;
    }
}
