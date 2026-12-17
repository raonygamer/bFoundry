#include <foundry/debug/http/ModCommand.hpp>

#include <algorithm>
#include <mutex>
#include <stdexcept>
#include <utility>
#include <vector>

namespace foundry::debug::http
{
    namespace
    {
        /// Registrations in start order. The listener reads them while the title thread adds and removes.
        std::vector<const ModCommand*> Registry;
        std::mutex RegistryLock; ///< Guards Registry, never held during a handler.

        /// @param name Part of a route.
        /// @return Whether it consists of lowercase letters, digits and hyphens after a letter.
        bool IsName(std::string_view name) noexcept
        {
            return !name.empty() && name.front() >= 'a' && name.front() <= 'z' && std::ranges::all_of(name, [](char c)
            {
                return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
            });
        }
    }

    ModCommand::ModCommand(std::string_view mod, std::string_view name, Effect access, std::string help, Handler reply) :
        route(std::string(mod) + '.' + std::string(name)),
        summary(std::move(help)),
        effect(access),
        handler(std::move(reply))
    {
        if (!IsName(mod) || !IsName(name) || !handler)
        {
            throw std::invalid_argument("debug command");
        }
        const std::scoped_lock lock(RegistryLock);
        if (std::ranges::contains(Registry, route, &ModCommand::route))
        {
            throw std::invalid_argument("debug command already registered");
        }
        Registry.push_back(this);
    }

    ModCommand::~ModCommand()
    {
        const std::scoped_lock lock(RegistryLock);
        std::erase(Registry, this);
    }

    bool ModCommand::IsRoute(std::string_view route) noexcept
    {
        return route.contains('.');
    }

    bool ModCommand::OnlyReads(std::string_view route)
    {
        const std::scoped_lock lock(RegistryLock);
        const auto found = std::ranges::find(Registry, route, &ModCommand::route);
        return found != Registry.end() && (*found)->effect == Effect::Read;
    }

    JSON ModCommand::Run(const Command& command)
    {
        const ModCommand* target = nullptr;
        {
            const std::scoped_lock lock(RegistryLock);
            if (const auto found = std::ranges::find(Registry, command.Name, &ModCommand::route); found != Registry.end())
            {
                target = *found;
            }
        }
        // Only this thread withdraws commands, so the target outlives the call.
        return target ? target->handler(command) : JSON{ { "error", "unknown mod command" } };
    }

    JSON ModCommand::Describe()
    {
        auto result = JSON::array();
        const std::scoped_lock lock(RegistryLock);
        for (const ModCommand* command : Registry)
        {
            result.push_back({ { "name", command->route }, { "reads", command->effect == Effect::Read }, { "summary", command->summary } });
        }
        return result;
    }
}
