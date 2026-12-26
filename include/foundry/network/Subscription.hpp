#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <memory>

namespace foundry::network
{
    /// Implementation types shared by network handles.
    namespace detail
    {
        class ListenerTable;
    }

    /// A single packet or connection handler. Dropping the token unsubscribes.
    /// @note Use and release on the title thread. Safe after context removal.
    class FOUNDRY_API Subscription
    {
    public:
        /// Empty handle, ready for move assignment.
        Subscription() = default;
        /// @param other Handler to take.
        Subscription(Subscription&& other) noexcept;
        /// @param other Handler replacing the current one.
        /// @return This token.
        Subscription& operator=(Subscription&& other) noexcept;
        /// Unsubscribes if still registered.
        ~Subscription();

        /// Stops delivery immediately, including later callbacks in the current dispatch.
        void Reset() noexcept;
        /// @return True until unsubscribed or the owner or context goes away.
        explicit operator bool() const noexcept;

    private:
        friend class detail::ListenerTable;
        /// @param table Listener directory.
        /// @param serial Unique number within the directory.
        Subscription(std::weak_ptr<detail::ListenerTable> table, std::uint64_t serial) noexcept;

        std::weak_ptr<detail::ListenerTable> listeners; ///< Context-local directory.
        std::uint64_t id = 0;                           ///< Zero for an empty subscription.
    };
}
