#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>

namespace runner
{
    class Input;
}

namespace foundry::input
{
    class ActiveDevice;
    class DesktopKeys;
    class KeyboardPad;

    // What a controller port's report is mapped in.
    struct PortContext
    {
        std::uint32_t Port = 0;
        // A menu takes the input.
        bool Menu = false;
        // The view turns with the mouse.
        bool RelativePointer = false;
        // Text is typed.
        bool TextEntry = false;
        // The keyboard and mouse play on this port, the first, while the window has them.
        bool DesktopAvailable = false;
    };

    // The title's window as the keyboard and mouse reach the game: the mouse's motion turns
    // the view while the camera takes it, and its wheel works the menus otherwise; the
    // pointer shows over the menus while the keyboard and mouse are used, and is captured
    // in play. Polled on the title's threads, as the title reads its controllers and turns
    // its view. Thread-safe.
    class FOUNDRY_API DesktopWindow
    {
    public:
        DesktopWindow(runner::Input& input, ActiveDevice& device, DesktopKeys& keys, KeyboardPad& pad) noexcept;
        ~DesktopWindow();
        DesktopWindow(const DesktopWindow&) = delete;
        DesktopWindow& operator=(const DesktopWindow&) = delete;

        // Takes in what the mouse did, and lets go of everything as the window loses the
        // focus.
        void poll();

        PortContext context(std::uint32_t port) const;

        // Whether a menu takes the input, as the menus set it each frame they run; it lapses
        // where they stop.
        void setMenu(bool menu);
        bool menu() const noexcept;

        // Whether an options screen captures a key or button, which the pointer and the
        // wheel then leave alone.
        void setInputReserved(bool reserved) noexcept
        {
            m_Reserved.store(reserved, std::memory_order_relaxed);
        }

        bool inputReserved() const noexcept
        {
            return m_Reserved.load(std::memory_order_relaxed);
        }

        // The mouse's motion since the camera last took it, in counts; none where the camera
        // had not taken it lately, which drops what came before, or the mouse did not move.
        // Taking it keeps the view turning with the mouse.
        std::optional<std::pair<float, float>> take();

        // While diverted, the motion the camera takes turns nothing: it is kept for
        // takeDiverted instead, as the debug overlay's free camera flies by it.
        void setDiverted(bool diverted);

        bool diverted() const noexcept
        {
            return m_Diverted.load(std::memory_order_relaxed);
        }

        // The motion diverted since this was last called, in counts.
        std::pair<float, float> takeDiverted();

        // The wheel's notches over the menus since this was last called.
        std::int32_t takeWheel() noexcept
        {
            return m_Wheel.exchange(0, std::memory_order_relaxed);
        }

        // Where the pointer is over the picture, from 0 to 1, while it shows over a menu, and
        // whether the left button is held.
        std::optional<std::array<float, 2>> visible(bool& down) const;

        // Whether the left button is held and played, as a click to skip a film.
        bool leftMouse() const;

        // While on, what the keys type is gathered and the bindings let go.
        void setTextEntry(bool on);

        bool textEntry() const noexcept
        {
            return m_Text.load(std::memory_order_relaxed);
        }

        std::optional<char32_t> takeText();

    private:
        using Clock = std::chrono::steady_clock;

        // Whether the camera took the mouse's motion lately.
        bool relativeMode() const noexcept;
        bool active() const noexcept;
        // Lets go of what is held and gathered.
        void release();
        // Captures the pointer in play and shows it over the menus.
        void applyCursor();

        runner::Input& m_Input;
        ActiveDevice& m_Device;
        DesktopKeys& m_Keys;
        KeyboardPad& m_Pad;
        std::atomic<bool> m_Menu = false;
        std::atomic<bool> m_Reserved = false;
        std::atomic<bool> m_Text = false;
        std::atomic<bool> m_Diverted = false;
        float m_DivertedX = 0.f;
        float m_DivertedY = 0.f;
        std::atomic<std::int32_t> m_Wheel = 0;
        std::atomic<Clock::rep> m_LastRelative = 0;
        std::atomic<Clock::rep> m_LastMenu = 0;

        std::mutex m_Mutex;
        float m_MotionX = 0.f;
        float m_MotionY = 0.f;
        std::uint32_t m_Buttons = 0;
        bool m_Focused = false;
    };
}
