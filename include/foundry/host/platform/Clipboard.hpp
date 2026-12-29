#pragma once

#include <foundry/Export.hpp>

#include <atomic>
#include <memory>
#include <string>
#include <string_view>

namespace foundry::host::platform
{
    class Window;

    /// One explicit, asynchronous menu action. Release the request to cancel
    /// before the window thread picks it up. Clipboard contents are never polled.
    class FOUNDRY_API Clipboard
    {
    public:
        /// Completion reported by the event thread.
        enum class State
        {
            Pending, ///< Waiting for the main thread.
            Done,    ///< Text copied or a paste ready to read.
            Failed,  ///< Focus lost, clipboard unavailable or data outside the requested bound.
        };

        /// @param window Active window, null when headless.
        /// @param text UTF-8 text to publish, without embedded nulls.
        /// @return Pending copy, empty for an invalid or busy window.
        static std::shared_ptr<Clipboard> Copy(Window* window, std::string text);
        /// @param window Active window, null when headless.
        /// @param limit Maximum UTF-8 bytes to accept. Oversize input fails in full.
        /// @return Pending paste, empty for an invalid or busy window.
        static std::shared_ptr<Clipboard> Paste(Window* window, std::size_t limit);
        /// @return Current completion state.
        State GetState() const noexcept;
        /// @return The complete pasted text after success, otherwise an empty view.
        std::string_view GetText() const noexcept;

    private:
        friend class Window;
        /// @param window Window owning the event queue.
        /// @param text Nonempty UTF-8 for a copy.
        /// @param limit Paste limit in bytes or zero for a copy.
        /// @return Pending operation or an empty handle.
        static std::shared_ptr<Clipboard> Queue(Window* window, std::string text, std::size_t limit);
        /// @param text UTF-8 source.
        /// @param limit Maximum size accepted.
        Clipboard(std::string text, std::size_t limit);
        /// @param focused Whether the requester still has focus.
        void Apply(bool focused);

        std::string value;                         ///< Transferred on the main thread and immutable after completion.
        std::size_t maximum;                       ///< Zero for a copy.
        std::atomic<State> state = State::Pending; ///< Publishes completion to the requesting thread.
    };
}
