#include <blackout/mods/LoadOrder.hpp>

#include <blackout/mods/ModPreferences.hpp>

#include <blackout/Mod.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <set>

namespace blackout::mods
{
    namespace
    {
        class Planner
        {
        public:
            Planner(const std::map<std::string, InstalledMod>& installed, const Manifest& runtime) :
                m_Installed(installed),
                m_Runtime(runtime)
            {
                for (const auto& [uuid, mod] : installed)
                {
                    if (!mod.Info.ID.empty())
                    {
                        m_ByID.emplace(mod.Info.ID, &mod);
                    }
                }
            }

            // Adds mod after what it needs; returns why it cannot load, or none.
            std::optional<std::string> add(const InstalledMod& mod)
            {
                const std::string& uuid = mod.Info.UUID;
                if (const auto failed = m_Failed.find(uuid); failed != m_Failed.end())
                {
                    return failed->second;
                }
                if (m_Added.contains(uuid))
                {
                    return std::nullopt;
                }
                if (!m_Visiting.insert(uuid).second)
                {
                    return "it depends on itself through other mods";
                }
                std::optional<std::string> problem = check(mod);
                m_Visiting.erase(uuid);
                if (problem)
                {
                    m_Failed.emplace(uuid, *problem);
                    return problem;
                }
                m_Added.insert(uuid);
                m_Order.push_back(&mod);
                return std::nullopt;
            }

            std::vector<const InstalledMod*> take()
            {
                return std::move(m_Order);
            }

        private:
            const InstalledMod* lookUp(const std::string& reference) const
            {
                if (const auto found = m_Installed.find(reference); found != m_Installed.end())
                {
                    return &found->second;
                }
                const auto named = m_ByID.find(reference);
                return named == m_ByID.end() ? nullptr : named->second;
            }

            std::optional<std::string> check(const InstalledMod& mod)
            {
                if (mod.Info.APIVersion != ModABIVersion)
                {
                    return std::format("it is built for mod API {}, and this runtime loads mod API {}", mod.Info.APIVersion, ModABIVersion);
                }
                for (const Dependency& dependency : mod.Info.Dependencies)
                {
                    if (dependency.Reference == m_Runtime.ID || dependency.Reference == m_Runtime.UUID)
                    {
                        if (!dependency.Versions.matches(m_Runtime.Version))
                        {
                            return std::format("it needs the runtime {}, and this is {}", dependency.Versions.text(), m_Runtime.VersionText);
                        }
                        continue;
                    }
                    const InstalledMod* needed = lookUp(dependency.Reference);
                    if (!needed)
                    {
                        if (dependency.Optional)
                        {
                            continue;
                        }
                        return std::format("it needs {}, which is not installed", dependency.Reference);
                    }
                    if (!dependency.Versions.matches(needed->Info.Version))
                    {
                        return std::format("it needs {} {}, and {} is installed", dependency.Reference, dependency.Versions.text(), needed->Info.VersionText);
                    }
                    if (const std::optional<std::string> problem = add(*needed))
                    {
                        return std::format("it needs {}, which cannot load: {}", dependency.Reference, *problem);
                    }
                }
                return std::nullopt;
            }

            const std::map<std::string, InstalledMod>& m_Installed;
            const Manifest& m_Runtime;
            std::map<std::string, const InstalledMod*> m_ByID;
            std::set<std::string> m_Added;
            std::set<std::string> m_Visiting;
            std::map<std::string, std::string> m_Failed;
            std::vector<const InstalledMod*> m_Order;
        };
    }

    LoadPlan LoadOrder::plan(const std::map<std::string, InstalledMod>& installed, const Manifest& runtime, const ModPreferences& preferences)
    {
        Planner planner(installed, runtime);
        LoadPlan result;
        for (const auto& [uuid, mod] : installed)
        {
            if (!mod.Info.AlwaysActive && !preferences.enabled(uuid, mod.Info.DefaultEnabled))
            {
                continue;
            }
            if (const std::optional<std::string> problem = planner.add(mod))
            {
                result.Problems.emplace(uuid, *problem);
            }
        }
        result.Order = planner.take();
        return result;
    }

    bool LoadOrder::loads(const LoadPlan& plan, const std::string& uuid)
    {
        return std::ranges::any_of(plan.Order, [&uuid](const InstalledMod* mod)
        {
            return mod->Info.UUID == uuid;
        });
    }
}
