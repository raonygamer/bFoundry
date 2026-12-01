#include "runtime/mods/lifecycle/ActivationPolicy.hpp"
#include "ModPreferences.hpp"
#include <algorithm>

namespace mods
{
    std::set<std::string> ActivationPolicy::selected(const LoadPlan& plan, const std::map<std::string, const Manifest*>& manifests, const ModPreferences& preferences)
    {
        std::set<std::string> result;
        for (auto it = plan.Order.rbegin(); it != plan.Order.rend(); ++it)
        {
            const auto& manifest = *manifests.at(*it);
            if (!manifest.AlwaysActive && !result.contains(*it) && !preferences.requested(*it, manifest.DefaultEnabled))
                continue;
            result.insert(*it);
            for (const auto& dependency : manifest.Dependencies)
                if (!dependency.Optional && preferences.requested(dependency.Reference, true))
                    result.insert(dependency.Reference);
        }
        return result;
    }

    void ActivationPolicy::initialize(const LoadPlan& plan, const std::map<std::string, const Manifest*>& manifests, const std::set<std::string>& enabled)
    {
        std::set<std::string> available;
        for (const auto& uuid : plan.Order)
        {
            const auto& manifest = *manifests.at(uuid);
            auto& required = m_Required[uuid];
            for (const auto& dep : manifest.Dependencies)
                if (!dep.Optional)
                    required.push_back(dep.Reference);
            if (manifest.AlwaysActive)
                m_AlwaysActive.merge(requiredFor(uuid));
        }
        for (const auto& uuid : plan.Order)
        {
            const auto& manifest = *manifests.at(uuid);
            const auto& required = m_Required.at(uuid);
            const bool active = (alwaysActive(uuid) || enabled.contains(uuid)) && std::ranges::all_of(required, [&](const auto& id)
            {
                return available.contains(id);
            });
            if (active)
                available.insert(uuid);
            if (!manifest.RequiresRestart)
                continue;
            if (active)
                m_OnUntilRestart.merge(requiredFor(uuid));
            else
                m_OffUntilRestart.insert(uuid);
        }
    }

    std::set<std::string> ActivationPolicy::requiredFor(const std::string& uuid) const
    {
        std::set<std::string> result;
        std::vector<std::string> queue{ uuid };
        while (!queue.empty())
        {
            auto id = std::move(queue.back());
            queue.pop_back();
            if (!result.insert(id).second)
                continue;
            const auto& required = m_Required.at(id);
            queue.insert(queue.end(), required.begin(), required.end());
        }
        return result;
    }

    bool ActivationPolicy::alwaysActive(const std::string& uuid) const
    {
        return m_AlwaysActive.contains(uuid);
    }

    bool ActivationPolicy::effective(const std::string& uuid, bool requested) const
    {
        return alwaysActive(uuid) || m_OnUntilRestart.contains(uuid) || (requested && !m_OffUntilRestart.contains(uuid));
    }
}
