#include <blackout/mods/ServiceTable.hpp>

#include <iterator>
#include <utility>

namespace blackout::mods
{
    bool ServiceTable::publish(const void* owner, std::string_view name, std::shared_ptr<const void> service)
    {
        if (!service || name.empty())
        {
            return false;
        }
        std::scoped_lock lock(m_Mutex);
        return m_Services.try_emplace(std::string(name), Entry{ owner, std::move(service) }).second;
    }

    std::shared_ptr<const void> ServiceTable::find(std::string_view name) const
    {
        std::scoped_lock lock(m_Mutex);
        const auto found = m_Services.find(name);
        return found == m_Services.end() ? nullptr : found->second.Service;
    }

    std::vector<std::shared_ptr<const void>> ServiceTable::withdraw(const void* owner)
    {
        std::vector<std::shared_ptr<const void>> withdrawn;
        std::scoped_lock lock(m_Mutex);
        std::erase_if(m_Services, [&](auto& entry)
        {
            if (entry.second.Owner != owner)
            {
                return false;
            }
            withdrawn.push_back(std::move(entry.second.Service));
            return true;
        });
        return withdrawn;
    }
}
