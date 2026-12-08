#include <foundry/input/desktop/DesktopWindow.hpp>

#include <foundry/input/controls/ActiveDevice.hpp>
#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/input/keyboard/KeyboardPad.hpp>

#include <runner/Input.hpp>

#include <utility>

namespace foundry::input
{
    namespace
    {
        // The camera polls the mouse every frame it turns the view, and the menus set their
        // mode every frame they run; older than this, either lapses.
        constexpr std::chrono::milliseconds RelativeTimeout(250);
    }

    DesktopWindow::DesktopWindow(runner::Input& input, ActiveDevice& device, DesktopKeys& keys, KeyboardPad& pad) noexcept :
        m_Input(input),
        m_Device(device),
        m_Keys(keys),
        m_Pad(pad)
    {
    }

    DesktopWindow::~DesktopWindow()
    {
        m_Input.setMouseCaptured(false);
        m_Input.setCursorShown(true);
        m_Input.setTextInput(false);
    }

    bool DesktopWindow::relativeMode() const noexcept
    {
        const Clock::rep previous = m_LastRelative.load(std::memory_order_relaxed);
        return previous != 0 && Clock::now().time_since_epoch().count() - previous < std::chrono::duration_cast<Clock::duration>(RelativeTimeout).count();
    }

    bool DesktopWindow::menu() const noexcept
    {
        const Clock::rep previous = m_LastMenu.load(std::memory_order_relaxed);
        return m_Menu.load(std::memory_order_relaxed) && previous != 0 && Clock::now().time_since_epoch().count() - previous < std::chrono::duration_cast<Clock::duration>(RelativeTimeout).count();
    }

    bool DesktopWindow::active() const noexcept
    {
        return m_Input.focused();
    }

    void DesktopWindow::poll()
    {
        std::scoped_lock lock(m_Mutex);
        if (!m_Input.focused())
        {
            if (m_Focused)
            {
                release();
            }
            m_Focused = false;
            static_cast<void>(m_Input.takeMouseMotion());
            applyCursor();
            return;
        }
        m_Focused = true;
        const std::uint32_t buttons = m_Input.mouseButtons();
        const runner::MouseMotion motion = m_Input.takeMouseMotion();
        const PointerPacket packet = { .Down = buttons & ~m_Buttons, .Up = m_Buttons & ~buttons, .MotionOrWheel = motion.X != 0.f || motion.Y != 0.f || motion.Wheel != 0 };
        m_Buttons = buttons;
        if ((packet.Down != 0 || packet.Up != 0 || packet.MotionOrWheel) && m_Device.pointer(packet))
        {
            m_Keys.turnWheel(motion.Wheel);
            m_Device.desktop();
            if (!relativeMode())
            {
                if (motion.Wheel != 0 && !inputReserved())
                {
                    m_Wheel.fetch_add(motion.Wheel, std::memory_order_relaxed);
                }
            }
            else
            {
                m_MotionX += motion.X;
                m_MotionY += motion.Y;
            }
        }
        applyCursor();
    }

    void DesktopWindow::release()
    {
        m_MotionX = 0.f;
        m_MotionY = 0.f;
        m_Buttons = 0;
        m_Pad.suspend();
        while (m_Input.takeText())
        {
        }
    }

    void DesktopWindow::applyCursor()
    {
        m_Input.setMouseCaptured(active() && relativeMode());
        m_Input.setCursorShown(menu() && m_Device.keyboardActive());
    }

    PortContext DesktopWindow::context(std::uint32_t port) const
    {
        return { .Port = port, .Menu = menu(), .RelativePointer = relativeMode(), .TextEntry = textEntry(), .DesktopAvailable = port == 0 && active() };
    }

    void DesktopWindow::setMenu(bool menu)
    {
        m_LastMenu.store(Clock::now().time_since_epoch().count(), std::memory_order_relaxed);
        if (m_Menu.exchange(menu, std::memory_order_relaxed) == menu)
        {
            return;
        }
        if (menu)
        {
            std::scoped_lock lock(m_Mutex);
            m_LastRelative.store(0, std::memory_order_relaxed);
            m_MotionX = 0.f;
            m_MotionY = 0.f;
        }
    }

    std::optional<std::pair<float, float>> DesktopWindow::take()
    {
        std::scoped_lock lock(m_Mutex);
        const Clock::rep now = Clock::now().time_since_epoch().count();
        const Clock::rep previous = m_LastRelative.exchange(now, std::memory_order_relaxed);
        const float x = std::exchange(m_MotionX, 0.f);
        const float y = std::exchange(m_MotionY, 0.f);
        const bool recent = previous != 0 && now - previous < std::chrono::duration_cast<Clock::duration>(RelativeTimeout).count();
        if (!recent || (x == 0.f && y == 0.f) || !active())
        {
            return std::nullopt;
        }
        if (m_Diverted.load(std::memory_order_relaxed))
        {
            m_DivertedX += x;
            m_DivertedY += y;
            return std::nullopt;
        }
        return std::pair{ x, y };
    }

    void DesktopWindow::setDiverted(bool diverted)
    {
        std::scoped_lock lock(m_Mutex);
        if (m_Diverted.exchange(diverted, std::memory_order_relaxed) != diverted)
        {
            m_DivertedX = 0.f;
            m_DivertedY = 0.f;
        }
    }

    std::pair<float, float> DesktopWindow::takeDiverted()
    {
        std::scoped_lock lock(m_Mutex);
        return { std::exchange(m_DivertedX, 0.f), std::exchange(m_DivertedY, 0.f) };
    }

    std::optional<std::array<float, 2>> DesktopWindow::visible(bool& down) const
    {
        if (!menu() || !m_Device.keyboardActive() || inputReserved() || !active())
        {
            return std::nullopt;
        }
        down = m_Keys.held(keys::LeftButton);
        return m_Input.pointer();
    }

    bool DesktopWindow::leftMouse() const
    {
        return active() && m_Keys.held(keys::LeftButton) && m_Pad.ready();
    }

    void DesktopWindow::setTextEntry(bool on)
    {
        if (m_Text.exchange(on, std::memory_order_relaxed) != on)
        {
            m_Input.setTextInput(on);
        }
    }

    std::optional<char32_t> DesktopWindow::takeText()
    {
        return textEntry() && active() ? m_Input.takeText() : std::nullopt;
    }
}
