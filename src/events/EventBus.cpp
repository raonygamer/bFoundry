#include <foundry/events/EventBus.hpp>

#include <algorithm>

namespace foundry::events
{
    EventBus::Subscription::Subscription(Subscription&& other) noexcept :
        bus(std::exchange(other.bus, nullptr)),
        id(std::exchange(other.id, 0))
    {
    }

    EventBus::Subscription& EventBus::Subscription::operator=(Subscription&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            bus = std::exchange(other.bus, nullptr);
            id = std::exchange(other.id, 0);
        }
        return *this;
    }

    EventBus::Subscription::~Subscription()
    {
        Reset();
    }

    void EventBus::Subscription::Reset() noexcept
    {
        if (EventBus* const owner = std::exchange(bus, nullptr))
        {
            owner->Unsubscribe(std::exchange(id, 0));
        }
    }

    EventBus::Subscription EventBus::Subscribe(std::string_view name, Handler handler, std::int32_t order)
    {
        if (!handler)
        {
            return {};
        }
        std::scoped_lock lock(mutex);
        const std::uint64_t id = nextID++;
        Entry entry = { .ID = id, .Order = order, .Call = std::move(handler) };
        if (depth != 0)
        {
            added.emplace_back(std::string(name), std::move(entry));
        }
        else
        {
            Insert(std::string(name), std::move(entry));
        }
        return Subscription(*this, id);
    }

    void EventBus::Publish(Event& event)
    {
        std::scoped_lock lock(mutex);
        const auto found = handlers.find(event.GetName());
        if (found == handlers.end())
        {
            return;
        }

        // Nothing is added to or erased from the list while its handlers run, though one
        // throws.
        struct Running
        {
            EventBus& Bus;

            ~Running()
            {
                if (--Bus.depth == 0)
                {
                    Bus.Settle();
                }
            }
        };

        depth++;
        const Running running = { *this };
        for (const Entry& entry : found->second)
        {
            if (entry.ID != 0)
            {
                entry.Call(event);
            }
        }
    }

    void EventBus::Unsubscribe(std::uint64_t id) noexcept
    {
        std::scoped_lock lock(mutex);
        const std::size_t pending = std::erase_if(added, [&](const auto& queued)
        {
            return queued.second.ID == id;
        });
        if (pending != 0)
        {
            return;
        }
        for (auto& [name, entries] : handlers)
        {
            const auto found = std::ranges::find(entries, id, &Entry::ID);
            if (found == entries.end())
            {
                continue;
            }
            if (depth != 0)
            {
                found->ID = 0;
                removed = true;
            }
            else
            {
                entries.erase(found);
            }
            return;
        }
    }

    void EventBus::Insert(std::string name, Entry entry)
    {
        std::vector<Entry>& entries = handlers[std::move(name)];
        const auto at = std::ranges::upper_bound(entries, entry.Order, {}, &Entry::Order);
        entries.insert(at, std::move(entry));
    }

    void EventBus::Settle()
    {
        if (removed)
        {
            removed = false;
            for (auto& [name, entries] : handlers)
            {
                std::erase_if(entries, [](const Entry& entry)
                {
                    return entry.ID == 0;
                });
            }
        }
        std::vector<std::pair<std::string, Entry>> queued = std::move(added);
        added.clear();
        for (auto& [name, entry] : queued)
        {
            Insert(std::move(name), std::move(entry));
        }
    }
}
