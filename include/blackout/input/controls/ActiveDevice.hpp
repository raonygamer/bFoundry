#pragma once

#include <blackout/Export.hpp>

#include <brunner/Input.hpp>

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>

namespace blackout::input
{
    // A change of the mouse's, as polled: the buttons that went down and up, as
    // brunner::MouseButton bits, and whether it moved or its wheel turned.
    struct PointerPacket
    {
        std::uint32_t Down = 0;
        std::uint32_t Up = 0;
        bool MotionOrWheel = false;
    };

    // Which the player uses: the keyboard and mouse, or a controller, and which of the
    // host's controllers was used last. A controller's touchpad moves the system's pointer
    // as a mouse would, so the mouse's buttons pressed while a finger is on one count as
    // the controller's. Thread-safe.
    class BLACKOUT_API ActiveDevice
    {
    public:
        // The keyboard or mouse was used: whether that changed which is active.
        bool desktop() noexcept
        {
            return select(true);
        }

        // A controller's report, after its triggers settle: whether a button held, a stick
        // pushed past half way or a trigger pulled, connected, made the controller active.
        bool observe(const brunner::ControllerPad& pad, bool connected, bool aimPressed) noexcept;

        // What a host's controller did.
        bool gamepad(const brunner::ControllerEvent& event);

        // Whether the mouse's packet is the mouse's own, rather than a touchpad's.
        bool pointer(const PointerPacket& packet);

        bool keyboardActive() const noexcept
        {
            return m_Keyboard.load(std::memory_order_relaxed);
        }

        // The device of the host's controller used last, or 0.
        std::uint32_t selectedGamepad() const noexcept
        {
            return m_Gamepad.load(std::memory_order_relaxed);
        }

        // The mouse buttons pressed by a touchpad, which the keyboard's bindings do not see.
        std::uint32_t suppressedButtons() const noexcept
        {
            return m_MouseButtons.load(std::memory_order_relaxed);
        }

    private:
        bool select(bool keyboard) noexcept
        {
            return m_Keyboard.load(std::memory_order_relaxed) != keyboard && m_Keyboard.exchange(keyboard, std::memory_order_relaxed) != keyboard;
        }

        std::atomic<bool> m_Keyboard = true;
        std::atomic<std::uint32_t> m_Gamepad = 0;
        std::atomic<std::uint32_t> m_MouseButtons = 0;
        std::mutex m_PointerMutex;
        // The fingers on each controller's touchpad, bit 0 its press.
        std::map<std::uint32_t, std::uint64_t> m_Contacts;
    };
}
