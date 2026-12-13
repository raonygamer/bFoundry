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
        DesktopWindow(runner::Input& hostInput, ActiveDevice& activeDevice, DesktopKeys& desktopKeys, KeyboardPad& keyboardPad) noexcept;
        ~DesktopWindow();
        DesktopWindow(const DesktopWindow&) = delete;
        DesktopWindow& operator=(const DesktopWindow&) = delete;

        // Takes in what the mouse did, and lets go of everything as the window loses the
        // focus.
        void Poll();

        PortContext Context(std::uint32_t port) const;

        // Whether a menu takes the input, as the menus set it each frame they run; it lapses
        // where they stop.
        void SetMenu(bool inMenu);
        bool IsMenu() const noexcept;

        // Whether an options screen captures a key or button, which the pointer and the
        // wheel then leave alone.
        void SetInputReserved(bool reserve) noexcept
        {
            reserved.store(reserve, std::memory_order_relaxed);
        }

        bool IsInputReserved() const noexcept
        {
            return reserved.load(std::memory_order_relaxed);
        }

        // The mouse's motion since the camera last took it, in counts; none where the camera
        // had not taken it lately, which drops what came before, or the mouse did not move.
        // Taking it keeps the view turning with the mouse.
        std::optional<std::pair<float, float>> Take();

        // While diverted, the motion the camera takes turns nothing: it is kept for
        // TakeDiverted instead, as the debug overlay's free camera flies by it.
        void SetDiverted(bool divert);

        bool IsDiverted() const noexcept
        {
            return diverted.load(std::memory_order_relaxed);
        }

        // The motion diverted since this was last called, in counts.
        std::pair<float, float> TakeDiverted();

        // The wheel's notches over the menus since this was last called.
        std::int32_t TakeWheel() noexcept
        {
            return wheel.exchange(0, std::memory_order_relaxed);
        }

        // Where the pointer is over the picture, from 0 to 1, while it shows over a menu, and
        // whether the left button is held.
        std::optional<std::array<float, 2>> Visible(bool& down) const;

        // Whether the left button is held and played, as a click to skip a film.
        bool IsLeftMouseHeld() const;

        // While on, what the keys type is gathered and the bindings let go.
        void SetTextEntry(bool on);

        bool IsTextEntry() const noexcept
        {
            return text.load(std::memory_order_relaxed);
        }

        std::optional<char32_t> TakeText();

    private:
        using Clock = std::chrono::steady_clock;

        // Whether the camera took the mouse's motion lately.
        bool IsRelativeMode() const noexcept;
        bool IsActive() const noexcept;
        // Lets go of what is held and gathered.
        void Release();
        // Captures the pointer in play and shows it over the menus.
        void ApplyCursor();

        runner::Input& input;
        ActiveDevice& device;
        DesktopKeys& keys;
        KeyboardPad& pad;
        std::atomic<bool> menu = false;
        std::atomic<bool> reserved = false;
        std::atomic<bool> text = false;
        std::atomic<bool> diverted = false;
        float divertedX = 0.f;
        float divertedY = 0.f;
        std::atomic<std::int32_t> wheel = 0;
        std::atomic<Clock::rep> lastRelative = 0;
        std::atomic<Clock::rep> lastMenu = 0;

        std::mutex mutex;
        float motionX = 0.f;
        float motionY = 0.f;
        std::uint32_t buttons = 0;
        bool focused = false;
    };
}
