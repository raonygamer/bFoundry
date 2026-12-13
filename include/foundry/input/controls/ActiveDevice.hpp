#pragma once

#include <foundry/Export.hpp>

#include <runner/Input.hpp>

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>

namespace foundry::input
{
    // A change of the mouse's, as polled: the buttons that went down and up, as
    // runner::MouseButton bits, and whether it moved or its wheel turned.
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
    class FOUNDRY_API ActiveDevice
    {
    public:
        // The keyboard or mouse was used: whether that changed which is active.
        bool Desktop() noexcept
        {
            return Select(true);
        }

        // A controller's report, after its triggers settle: whether a button held, a stick
        // pushed past half way or a trigger pulled, connected, made the controller active.
        bool Observe(const runner::ControllerPad& pad, bool connected, bool aimPressed) noexcept;

        // What a host's controller did.
        bool Gamepad(const runner::ControllerEvent& event);

        // Whether the mouse's packet is the mouse's own, rather than a touchpad's.
        bool Pointer(const PointerPacket& packet);

        bool IsKeyboardActive() const noexcept
        {
            return keyboard.load(std::memory_order_relaxed);
        }

        // The device of the host's controller used last, or 0.
        std::uint32_t GetSelectedGamepad() const noexcept
        {
            return gamepad.load(std::memory_order_relaxed);
        }

        // The mouse buttons pressed by a touchpad, which the keyboard's bindings do not see.
        std::uint32_t GetSuppressedButtons() const noexcept
        {
            return mouseButtons.load(std::memory_order_relaxed);
        }

    private:
        bool Select(bool useKeyboard) noexcept
        {
            return keyboard.load(std::memory_order_relaxed) != useKeyboard && keyboard.exchange(useKeyboard, std::memory_order_relaxed) != useKeyboard;
        }

        std::atomic<bool> keyboard = true;
        std::atomic<std::uint32_t> gamepad = 0;
        std::atomic<std::uint32_t> mouseButtons = 0;
        std::mutex pointerMutex;
        // The fingers on each controller's touchpad, bit 0 its press.
        std::map<std::uint32_t, std::uint64_t> contacts;
    };
}
