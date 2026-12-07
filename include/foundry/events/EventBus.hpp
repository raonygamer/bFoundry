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
    // Hands events to their handlers, by name: the runtime's, as its scenes are made, and
    // the mods' own, which any mod may subscribe to and publish. Handlers run on the
    // publisher's thread, in their order and then in the order they subscribed, one
    // publish at a time; a handler may publish, subscribe and unsubscribe. A subscription
    // lasts as long as its Subscription: a reloadable mod lets go of its own as it stops.
    // Thread-safe.
    class FOUNDRY_API EventBus
    {
    public:
        using Handler = std::function<void(Event&)>;

        // A handler subscribed, until it is destroyed or reset. Once reset returns, the
        // handler runs no more, unless it is what reset it.
        class FOUNDRY_API Subscription
        {
        public:
            Subscription() = default;
            Subscription(Subscription&& other) noexcept;
            Subscription& operator=(Subscription&& other) noexcept;
            ~Subscription();

            void reset() noexcept;

            explicit operator bool() const noexcept
            {
                return m_Bus != nullptr;
            }

        private:
            friend EventBus;

            Subscription(EventBus& bus, std::uint64_t id) noexcept :
                m_Bus(&bus),
                m_ID(id)
            {
            }

            EventBus* m_Bus = nullptr;
            std::uint64_t m_ID = 0;
        };

        EventBus() = default;
        EventBus(const EventBus&) = delete;
        EventBus& operator=(const EventBus&) = delete;

        // Subscribes handler to the events of type E. Handlers of a lower order run first.
        template <std::derived_from<Event> E>
        [[nodiscard]] Subscription subscribe(std::function<void(E&)> handler, std::int32_t order = 0)
        {
            return subscribe(E::Name, [handler = std::move(handler)](Event& event)
            {
                handler(static_cast<E&>(event));
            }, order);
        }

        // Subscribes handler to the events named name.
        [[nodiscard]] Subscription subscribe(std::string_view name, Handler handler, std::int32_t order = 0);

        // Hands event to the handlers of its name.
        void publish(Event& event);

    private:
        struct Entry
        {
            // 0 once unsubscribed while handlers run.
            std::uint64_t ID;
            std::int32_t Order;
            Handler Call;
        };

        void unsubscribe(std::uint64_t id) noexcept;
        void insert(std::string name, Entry entry);
        // Once no handler runs: adds what subscribed while they ran, and drops what left.
        void settle();

        std::recursive_mutex m_Mutex;
        std::map<std::string, std::vector<Entry>, std::less<>> m_Handlers;
        // Subscribed while handlers ran, added once none does.
        std::vector<std::pair<std::string, Entry>> m_Added;
        std::uint64_t m_NextID = 1;
        // Publishes under way on the thread that holds the lock.
        std::uint32_t m_Depth = 0;
        bool m_Removed = false;
    };
}
