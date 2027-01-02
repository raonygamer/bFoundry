#include <foundry/mods/ModSession.hpp>

#include <foundry/Identifier.hpp>
#include <foundry/Logger.hpp>

#include <algorithm>
#include <string_view>
#include <utility>

namespace foundry::mods
{
    namespace
    {
        /// Only synchronous startup can lend new callbacks to the runtime or other packages.
        thread_local const ModSession* Starting = nullptr;
    }

    bool ModSession::IsStarting() const noexcept
    {
        return Starting == this;
    }

    ModSession::ModSession(std::string packageID, std::string packageNamespace) :
        id(std::move(packageID)),
        space(std::move(packageNamespace)),
        services{ this, this->id.c_str(), this->space.c_str(), Lookup, Publish }
    {
        Provide(std::make_shared<Log>(this, [](void* owner, const char* line) noexcept
        {
            if (!line)
                return;
            try
            {
                Logger::Info("mods: {}: {}", static_cast<ModSession*>(owner)->id, line);
            }
            catch (...)
            {
                // A logging failure must never escape into the calling library.
            }
        }));
    }

    ModSession::~ModSession()
    {
        Stop();
    }

    bool ModSession::Add(std::vector<Binding>& list, const ServiceID& contract, const void* table)
    {
        if (!table || !contract.Name || !contract.Size || !contract.Version.Major || !Identifier(contract.Name))
            return false;
        for (const auto& entry : list)
            if (entry.Name == contract.Name && entry.Version.Major == contract.Version.Major)
                return false;
        list.push_back({ contract.Name, contract.Version, contract.Size, table });
        return true;
    }

    void ModSession::Import(const ModSession& provider)
    {
        if (withdrawn || callbacks || !provider.running)
            throw std::logic_error("invalid service import");
        available.insert(available.end(), provider.published.begin(), provider.published.end());
    }

    const void* ModSession::Lookup(void* owner, const ServiceID* request) noexcept
    {
        if (request && request->Name && request->Size)
            for (const auto& entry : static_cast<ModSession*>(owner)->available)
                if (entry.Version.Supports(request->Version) && entry.Size >= request->Size && entry.Name == request->Name)
                    return entry.Table;
        return nullptr;
    }

    std::uint32_t ModSession::Publish(void* owner, const ServiceID* contract, const void* table) noexcept
    {
        auto& session = *static_cast<ModSession*>(owner);
        if (!session.IsStarting() || !contract || !contract->Name)
            return 0;
        const std::string_view name = contract->Name;
        if (name.substr(0, name.find(':')) != session.space)
            return 0;
        try
        {
            return Add(session.published, *contract, table);
        }
        catch (...)
        {
            return 0;
        }
    }

    bool ModSession::Start(const ModModule& entry)
    {
        if (withdrawn || callbacks || !entry.IsCompatible() || space != entry.Namespace)
            return false;
        callbacks = &entry;
        for (std::uint32_t i = 0; i < entry.Count; ++i)
        {
            const auto& request = entry.Required[i];
            if (!Lookup(this, &request))
            {
                Logger::Error("mods: {} requires {} v{} ({} bytes)", id, request.Name ? request.Name : "<unnamed>", request.Version.ToString(), request.Size);
                return false;
            }
        }
        instance = entry.Create();
        if (!instance)
            return false;
        const auto* previous = std::exchange(Starting, this);
        running = entry.Start(instance, &services) != 0;
        Starting = previous;
        return running;
    }

    void ModSession::Withdraw() noexcept
    {
        if (std::exchange(withdrawn, true))
            return;
        running = false;
        published.clear();
        for (auto it = owners.rbegin(); it != owners.rend(); ++it)
        {
            if (it->Withdraw)
            {
                it->Withdraw();
            }
        }
    }

    void ModSession::Stop() noexcept
    {
        Withdraw();
        if (instance)
            callbacks->Stop(std::exchange(instance, nullptr));
        available.clear();
        owners.clear();
    }
}
