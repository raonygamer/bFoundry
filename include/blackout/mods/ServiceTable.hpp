#pragma once

#include <blackout/Export.hpp>

#include <blackout/Mod.hpp>

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace blackout::mods
{
    // The services every mod has offered, by name, with the mod that offered each, so that
    // a mod's go when it stops. Thread-safe.
    class BLACKOUT_API ServiceTable
    {
    public:
        bool publish(const void* owner, std::string_view name, std::shared_ptr<const void> service);
        std::shared_ptr<const void> find(std::string_view name) const;
        // Withdraws what owner offered, and gives it: those who hold one keep it.
        std::vector<std::shared_ptr<const void>> withdraw(const void* owner);

    private:
        struct Entry
        {
            const void* Owner;
            std::shared_ptr<const void> Service;
        };

        mutable std::mutex m_Mutex;
        std::map<std::string, Entry, std::less<>> m_Services;
    };

    // One mod's view of the table: what it offers is its own.
    class ModServices final : public ServiceRegistry
    {
    public:
        ModServices(ServiceTable& table, const void* owner) noexcept :
            m_Table(table),
            m_Owner(owner)
        {
        }

        bool publish(std::string_view name, std::shared_ptr<const void> service) override
        {
            return m_Table.publish(m_Owner, name, std::move(service));
        }

        std::shared_ptr<const void> find(std::string_view name) const override
        {
            return m_Table.find(name);
        }

    private:
        ServiceTable& m_Table;
        const void* m_Owner;
    };
}
