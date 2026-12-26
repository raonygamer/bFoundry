#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>

namespace foundry::host
{
    class Input;
}

namespace foundry::input
{
    class ActiveDevice;
    class DesktopKeys;
    class KeyboardPad;

    /// What a controller port's report is mapped in.
    struct PortContext
    {
        std::uint32_t Port = 0; ///< Zero-based port receiving the report.
        /// A menu takes the input.
        bool Menu = false;
        /// The view turns with the mouse.
        bool RelativePointer = false;
        /// Text is typed.
        bool TextEntry = false;
        /// The keyboard and mouse play on this port, the first, while the window has them.
        bool DesktopAvailable = false;
    };

    /// The title's window as the keyboard and mouse reach the game: the mouse's motion turns the view while the
    /// camera takes it, and its wheel works the menus otherwise; the pointer shows over the menus while the
    /// keyboard and mouse are used, and is captured in play. Polled on the title's threads, as the title reads
    /// its controllers and turns its view. Thread-safe.
    class FOUNDRY_API DesktopWindow
    {
    public:
        /// Starts with no recent camera or menu requests.
        ///
        /// @param hostInput Borrowed host cursor and input service.
        /// @param activeDevice Tracks the source of pointer events.
        /// @param desktopKeys Receives wheel taps and reports button state.
        /// @param keyboardPad Keyboard emulation to suspend on focus loss.
        DesktopWindow(foundry::host::Input& hostInput, ActiveDevice& activeDevice, DesktopKeys& desktopKeys, KeyboardPad& keyboardPad) noexcept;
        /// Releases capture, shows the system cursor and ends text collection.
        ~DesktopWindow();
        /// Leaves one owner responsible for restoring the cursor.
        DesktopWindow(const DesktopWindow&) = delete;
        /// Leaves one owner responsible for restoring the cursor.
        DesktopWindow& operator=(const DesktopWindow&) = delete;

        /// Takes in what the mouse did, and lets go of everything as the window loses the focus.
        void Poll();

        /// Collects the input modes needed to map a controller report.
        ///
        /// @param port Console port being read.
        /// @return Snapshot of the window modes, with desktop available only to focused port zero.
        PortContext Context(std::uint32_t port) const;

        /// Refreshes menu activity and drops relative motion when entering a menu.
        ///
        /// @param inMenu Whether the current page takes menu input.
        /// @param scene Whether the scene stack owns this page's pointer.
        void SetMenu(bool inMenu, bool scene = false);
        /// Assigns the pointer to the scene stack independently of front end updates and device prompts.
        ///
        /// @param captured Whether a modal scene owns the pointer.
        /// @param show Whether the modal overlay needs a persistent pointer.
        void SetSceneCapture(bool captured, bool show);
        /// Checks menu activity with its timeout.
        ///
        /// @return True when a recent update declared an active menu.
        bool IsMenu() const noexcept;

        /// Reserves pointer and wheel actions for binding capture.
        ///
        /// @param reserve Whether a binding screen owns input.
        void SetInputReserved(bool reserve) noexcept
        {
            reserved.store(reserve, std::memory_order_relaxed);
        }

        /// Checks the binding capture request.
        ///
        /// @return True when ordinary menu input should defer.
        bool IsInputReserved() const noexcept
        {
            return reserved.load(std::memory_order_relaxed);
        }

        /// Drains motion and renews relative mode for the next poll.
        ///
        /// @return Horizontal and vertical counts or no value when stale, idle, unfocused or diverted.
        std::optional<std::pair<float, float>> Take();

        /// Routes subsequent camera turns to the debug camera and clears stale data on a transition.
        ///
        /// @param divert Whether Take should accumulate motion for TakeDiverted.
        void SetDiverted(bool divert);

        /// Checks who owns the next relative motion.
        ///
        /// @return True while the debug camera receives the counts.
        bool IsDiverted() const noexcept
        {
            return diverted.load(std::memory_order_relaxed);
        }

        /// Drains motion withheld from the game's camera.
        ///
        /// @return Horizontal and vertical counts since the last drain.
        std::pair<float, float> TakeDiverted();

        /// Consumes accumulated notches only for the current owner of the pointer.
        /// @param scene True for the scene stack, false for the title's front end.
        ///
        /// @return Signed notches accumulated since the last call.
        std::int32_t TakeWheel(bool scene = false) noexcept
        {
            return (scenePage || sceneCapture.load(std::memory_order_relaxed)) == scene ? wheel.exchange(0, std::memory_order_relaxed) : 0;
        }

        /// Samples the pointer for desktop-driven menus.
        ///
        /// @param down Receives the left button state when pointer input is eligible.
        /// @return Normalized picture position or no value if unavailable, unfocused, reserved or outside menu
        ///         mode.
        std::optional<std::array<float, 2>> Visible(bool& down) const;

        /// Tests for a primary click usable to skip a film.
        ///
        /// @return True while focused with the button held and keyboard pad ready.
        bool IsLeftMouseHeld() const;

        /// Starts or stops host text collection and changes binding interpretation.
        ///
        /// @param on Whether text entry is active.
        void SetTextEntry(bool on);

        /// Checks the current input mode.
        ///
        /// @return True when typed characters should go to a text field.
        bool IsTextEntry() const noexcept
        {
            return text.load(std::memory_order_relaxed);
        }

        /// Consumes one queued character.
        ///
        /// @return Oldest code point or no value outside focused text entry or with an empty queue.
        std::optional<char32_t> TakeText();

    private:
        /// Monotonic source for expiring input modes.
        using Clock = std::chrono::steady_clock;

        /// Checks how recently the camera took motion.
        ///
        /// @return True while the last request is within the timeout.
        bool IsRelativeMode() const noexcept;
        /// Checks keyboard focus.
        ///
        /// @return True while the title window has focus.
        bool IsActive() const noexcept;
        /// Lets go of what is held and gathered.
        void Release();
        /// Captures the pointer in play and shows it over the menus.
        void ApplyCursor();
        /// Drops motion accumulated for the previous pointer owner under the polling lock.
        void ResetMotion();

        foundry::host::Input& input;              ///< Host service controlling pointer capture and text collection.
        ActiveDevice& device;                     ///< Determines whether the desktop owns the visible pointer.
        DesktopKeys& keys;                        ///< Routes wheel taps and filters touchpad clicks.
        KeyboardPad& pad;                         ///< Keyboard report suspended on focus loss.
        bool scenePage = false;                   ///< Nonmodal native page on the title thread.
        std::atomic<bool> sceneCapture = false;   ///< Scene ownership persists until explicitly released.
        bool sceneCursor = false;                 ///< Protected by the mouse polling lock.
        std::atomic<bool> reserved = false;       ///< Whether a binding capture owns pointer input.
        std::atomic<bool> text = false;           ///< Whether typed characters are being collected.
        std::atomic<bool> diverted = false;       ///< Whether camera turns go to the debug view.
        float divertedX = 0.f;                    ///< Horizontal counts waiting for the debug camera.
        float divertedY = 0.f;                    ///< Vertical counts waiting for the debug camera.
        std::atomic<std::int32_t> wheel = 0;      ///< Pending notches for menu navigation.
        std::atomic<Clock::rep> lastRelative = 0; ///< Clock ticks of the last relative motion request.
        std::atomic<Clock::rep> lastMenu = 0;     ///< Clock ticks of the last menu update.

        std::mutex mutex;          ///< Serializes mouse polling, motion transfer and resets.
        float motionX = 0.f;       ///< Horizontal counts waiting for Take.
        float motionY = 0.f;       ///< Vertical counts waiting for Take.
        std::uint32_t buttons = 0; ///< Previous button mask used to find transitions.
        bool focused = false;      ///< Focus during the previous mouse poll.
    };
}
