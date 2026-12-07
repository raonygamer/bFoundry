#include <foundry/events/EventBus.hpp>

#include <algorithm>

namespace foundry::events
{
    EventBus::Subscription::Subscription(Subscription&& other) noexcept :
        m_Bus(std::exchange(other.m_Bus, nullptr)),
        m_ID(std::exchange(other.m_ID, 0))
    {
    }

    EventBus::Subscription& EventBus::Subscription::operator=(Subscription&& other) noexcept
    {
        if (this != &other)
        {
            reset();
            m_Bus = std::exchange(other.m_Bus, nullptr);
            m_ID = std::exchange(other.m_ID, 0);
        }
        return *this;
    }

    EventBus::Subscription::~Subscription()
    {
        reset();
    }

    void EventBus::Subscription::reset() noexcept
    {
        if (EventBus* const bus = std::exchange(m_Bus, nullptr))
        {
            bus->unsubscribe(std::exchange(m_ID, 0));
        }
    }

    EventBus::Subscription EventBus::subscribe(std::string_view name, Handler handler, std::int32_t order)
    {
        if (!handler)
        {
            return {};
        }
        std::scoped_lock lock(m_Mutex);
        const std::uint64_t id = m_NextID++;
        Entry entry = { .ID = id, .Order = order, .Call = std::move(handler) };
        if (m_Depth != 0)
        {
            m_Added.emplace_back(std::string(name), std::move(entry));
        }
        else
        {
            insert(std::string(name), std::move(entry));
        }
        return Subscription(*this, id);
    }

    void EventBus::publish(Event& event)
    {
        std::scoped_lock lock(m_Mutex);
        const auto found = m_Handlers.find(event.name());
        if (found == m_Handlers.end())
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
                if (--Bus.m_Depth == 0)
                {
                    Bus.settle();
                }
            }
        };

        m_Depth++;
        const Running running = { *this };
        for (const Entry& entry : found->second)
        {
            if (entry.ID != 0)
            {
                entry.Call(event);
            }
        }
    }

    void EventBus::unsubscribe(std::uint64_t id) noexcept
    {
        std::scoped_lock lock(m_Mutex);
        const std::size_t pending = std::erase_if(m_Added, [&](const auto& added)
        {
            return added.second.ID == id;
        });
        if (pending != 0)
        {
            return;
        }
        for (auto& [name, entries] : m_Handlers)
        {
            const auto found = std::ranges::find(entries, id, &Entry::ID);
            if (found == entries.end())
            {
                continue;
            }
            if (m_Depth != 0)
            {
                found->ID = 0;
                m_Removed = true;
            }
            else
            {
                entries.erase(found);
            }
            return;
        }
    }

    void EventBus::insert(std::string name, Entry entry)
    {
        std::vector<Entry>& entries = m_Handlers[std::move(name)];
        const auto at = std::ranges::upper_bound(entries, entry.Order, {}, &Entry::Order);
        entries.insert(at, std::move(entry));
    }

    void EventBus::settle()
    {
        if (m_Removed)
        {
            m_Removed = false;
            for (auto& [name, entries] : m_Handlers)
            {
                std::erase_if(entries, [](const Entry& entry)
                {
                    return entry.ID == 0;
                });
            }
        }
        std::vector<std::pair<std::string, Entry>> added = std::move(m_Added);
        m_Added.clear();
        for (auto& [name, entry] : added)
        {
            insert(std::move(name), std::move(entry));
        }
    }
}
