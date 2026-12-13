#pragma once

#include <foundry/Export.hpp>
#include <foundry/events/Event.hpp>

#include <concepts>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace foundry::events
{
    /// Hands events to their handlers, by name: the runtime's, as its scenes are made, and the
    /// mods' own, which any mod may subscribe to and publish.
    ///
    /// Handlers run on the publisher's thread, in their order and then in the order they
    /// subscribed, one publish at a time; a handler may publish, subscribe and unsubscribe. A
    /// subscription lasts as long as its Subscription: a reloadable mod lets go of its own as it
    /// stops.
    ///
    /// @note Thread-safe.
    class FOUNDRY_API EventBus
    {
    public:
        /// A handler of the events of one name, given each as it is published.
        using Handler = std::function<void(Event&)>;

        /// A handler subscribed, until it is destroyed or reset.
        ///
        /// Once Reset returns, the handler runs no more, unless it is what reset it.
        class FOUNDRY_API Subscription
        {
        public:
            /// Creates an empty subscription that can receive a handler by move assignment.
            Subscription() = default;
            /// Takes over @p other's subscription, leaving @p other empty.
            ///
            /// @param other The subscription to take over.
            Subscription(Subscription&& other) noexcept;
            /// Unsubscribes this one's handler, then takes over @p other's subscription, leaving
            /// @p other empty.
            ///
            /// @param other The subscription to take over.
            /// @return This subscription.
            Subscription& operator=(Subscription&& other) noexcept;
            /// Unsubscribes the handler.
            ~Subscription();

            /// Unsubscribes the handler and leaves this one empty; does nothing if it is empty.
            void Reset() noexcept;

            /// Whether a handler is subscribed through this one.
            ///
            /// @return False once it is reset or moved from, or if Subscribe refused the handler.
            explicit operator bool() const noexcept
            {
                return bus != nullptr;
            }

        private:
            /// Makes subscriptions and is told when they end.
            friend EventBus;

            /// A subscription of the handler @p subscriptionID on @p owner.
            ///
            /// @param owner The bus the handler is subscribed on, which outlives the subscription.
            /// @param subscriptionID The handler's number on @p owner.
            Subscription(EventBus& owner, std::uint64_t subscriptionID) noexcept :
                bus(&owner),
                id(subscriptionID)
            {
            }

            EventBus* bus = nullptr; ///< The bus the handler is subscribed on, or null once empty.
            std::uint64_t id = 0;    ///< The handler's number on the bus, or 0 once empty.
        };

        /// Starts with no handlers.
        ///
        /// @note Keep the bus alive until all subscriptions have been reset or destroyed.
        EventBus() = default;
        /// Not copyable: subscriptions point at their bus.
        EventBus(const EventBus&) = delete;
        /// Not copyable: subscriptions point at their bus.
        EventBus& operator=(const EventBus&) = delete;

        /// Subscribes @p handler to the events of type @p E.
        ///
        /// @tparam E The event type, whose static `Name` names the events.
        /// @param handler Called with each event of the type as it is published.
        /// @param order Handlers of a lower order run first; those of the same order run in the
        ///              order they subscribed.
        /// @return The subscription, which unsubscribes @p handler once destroyed; empty if
        ///         @p handler is empty.
        template <std::derived_from<Event> E>
        [[nodiscard]] Subscription Subscribe(std::function<void(E&)> handler, std::int32_t order = 0)
        {
            return subscribe(E::Name, [handler = std::move(handler)](Event& event)
            {
                handler(static_cast<E&>(event));
            }, order);
        }

        /// Subscribes @p handler to the events named @p name.
        ///
        /// @param name The events' name.
        /// @param handler Called with each event of the name as it is published.
        /// @param order Handlers of a lower order run first; those of the same order run in the
        ///              order they subscribed.
        /// @return The subscription, which unsubscribes @p handler once destroyed; empty if
        ///         @p handler is empty.
        /// @note Subscribed while handlers run, it runs from the next publish on.
        [[nodiscard]] Subscription Subscribe(std::string_view name, Handler handler, std::int32_t order = 0);

        /// Hands @p event to the handlers of its name, on this thread, before returning.
        ///
        /// @param event The event, which the handlers may change.
        /// @note A handler's exception leaves the publish there and reaches the caller.
        void Publish(Event& event);

    private:
        /// A subscribed handler.
        struct Entry
        {
            std::uint64_t ID;   ///< Its number, or 0 once unsubscribed while handlers run.
            std::int32_t Order; ///< Where it runs among the handlers of its name, lowest first.
            Handler Call;       ///< The handler.
        };

        /// Removes the handler numbered @p id: at once, or once no handler runs, if some do.
        ///
        /// @param id The handler's number; one no longer subscribed is ignored.
        void Unsubscribe(std::uint64_t id) noexcept;
        /// Adds @p entry to the handlers of @p name, after those of its order or a lower one.
        ///
        /// @param name The events' name.
        /// @param entry The handler.
        void Insert(std::string name, Entry entry);
        /// Once no handler runs: adds what subscribed while they ran, and drops what left.
        void Settle();

        /// Guards everything below; recursive, as handlers call back into the bus.
        std::recursive_mutex mutex;
        /// The handlers of each name, in the order they run.
        std::map<std::string, std::vector<Entry>, std::less<>> handlers;
        /// Subscribed while handlers ran, added once none does.
        std::vector<std::pair<std::string, Entry>> added;
        std::uint64_t nextID = 1; ///< The number the next handler subscribed takes.
        /// Publishes under way on the thread that holds the lock.
        std::uint32_t depth = 0;
        bool removed = false; ///< Whether handlers left while others ran, to be dropped by Settle.
    };
}
