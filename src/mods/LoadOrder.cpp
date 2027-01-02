#include <foundry/mods/LoadOrder.hpp>

#include <foundry/mods/ModPreferences.hpp>

#include <foundry/Mod.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <set>

namespace foundry::mods
{
    namespace
    {
        /// Orders mods after what they need, remembering which it added and why others
        /// failed, so that each is checked once.
        class Planner
        {
        public:
            /// Indexes the installed mods by their IDs as well as their UUIDs.
            ///
            /// @param installedMods The installed mods, by UUID, which outlive the planner.
            /// @param runtimeManifest The runtime's manifest, which outlives the planner.
            Planner(const std::map<std::string, InstalledMod>& installedMods, const Manifest& runtimeManifest) :
                installed(installedMods),
                runtime(runtimeManifest)
            {
                for (const auto& [uuid, mod] : installedMods)
                {
                    if (!mod.Info.ID.empty())
                    {
                        byID.emplace(mod.Info.ID, &mod);
                    }
                }
            }

            /// Adds a mod after what it needs, which it adds first.
            ///
            /// @param mod The mod, one of the installed mods.
            /// @return Why the mod cannot load: an ABI it is not built for, a dependency
            ///         missing, in a version it does not accept or that cannot load itself, or
            ///         a cycle; none where it was added or had been.
            std::optional<std::string> Add(const InstalledMod& mod)
            {
                const std::string& uuid = mod.Info.UUID;
                if (const auto priorFailure = failed.find(uuid); priorFailure != failed.end())
                {
                    return priorFailure->second;
                }
                if (added.contains(uuid))
                {
                    return std::nullopt;
                }
                if (!visiting.insert(uuid).second)
                {
                    return "it depends on itself through other mods";
                }
                std::optional<std::string> problem = Check(mod);
                visiting.erase(uuid);
                if (!problem)
                {
                    const auto& space = mod.Info.Namespace;
                    if (space.empty() || space == runtime.Namespace)
                        problem = std::format("namespace '{}' is missing or reserved by the runtime", space);
                    else if (const auto [it, claimed] = owners.emplace(space, uuid); !claimed)
                        problem = std::format("namespace '{}' is already in use by {}", space, it->second);
                }
                if (problem)
                {
                    failed.emplace(uuid, *problem);
                    return problem;
                }
                added.insert(uuid);
                order.push_back(&mod);
                return std::nullopt;
            }

            /// Hands over the mods added, in order, leaving the planner without them.
            ///
            /// @return Each mod added, after those it depends on.
            std::vector<const InstalledMod*> Take()
            {
                return std::move(order);
            }

        private:
            /// Finds the installed mod a dependency names.
            ///
            /// @param reference A mod's UUID or ID.
            /// @return The mod, or null where none installed has that UUID or ID.
            const InstalledMod* LookUp(const std::string& reference) const
            {
                if (const auto found = installed.find(reference); found != installed.end())
                {
                    return &found->second;
                }
                const auto named = byID.find(reference);
                return named == byID.end() ? nullptr : named->second;
            }

            /// Checks a mod's ABI and dependencies, adding the mods it needs.
            ///
            /// @param mod The mod, one of the installed mods.
            /// @return Why the mod cannot load, or none where it can.
            std::optional<std::string> Check(const InstalledMod& mod)
            {
                if (!ModABIVersion.Supports(mod.Info.APIVersion))
                {
                    return std::format("it is built for mod API {}, and this runtime loads mod API {}", mod.Info.APIVersion.ToString(), ModABIVersion.ToString());
                }
                for (const Dependency& dependency : mod.Info.Dependencies)
                {
                    if (dependency.Reference == runtime.ID || dependency.Reference == runtime.UUID)
                    {
                        if (!dependency.Versions.Matches(runtime.Version))
                        {
                            return std::format("it needs the runtime {}, and this is {}", dependency.Versions.GetText(), runtime.VersionText);
                        }
                        continue;
                    }
                    const InstalledMod* needed = LookUp(dependency.Reference);
                    if (!needed)
                    {
                        if (dependency.Optional)
                        {
                            continue;
                        }
                        return std::format("it needs {}, which is not installed", dependency.Reference);
                    }
                    if (!dependency.Versions.Matches(needed->Info.Version))
                    {
                        return std::format("it needs {} {}, and {} is installed", dependency.Reference, dependency.Versions.GetText(), needed->Info.VersionText);
                    }
                    if (const std::optional<std::string> problem = Add(*needed))
                    {
                        return std::format("it needs {}, which cannot load: {}", dependency.Reference, *problem);
                    }
                }
                return std::nullopt;
            }

            const std::map<std::string, InstalledMod>& installed; ///< The installed mods, by UUID.
            const Manifest& runtime;                              ///< The runtime's manifest.
            std::map<std::string, const InstalledMod*> byID;      ///< The installed mods with an ID, by it.
            std::map<std::string, std::string> owners;            ///< Namespace to the UUID that actually entered the plan.
            std::set<std::string> added;                          ///< The UUIDs of the mods in the order.
            /// The UUIDs of the mods whose dependencies are being added, to find cycles.
            std::set<std::string> visiting;
            std::map<std::string, std::string> failed; ///< Why each mod that cannot load cannot, by UUID.
            std::vector<const InstalledMod*> order;    ///< The mods added, each after those it needs.
        };
    }

    LoadPlan LoadOrder::Plan(const std::map<std::string, InstalledMod>& installed, const Manifest& runtime, const ModPreferences& preferences)
    {
        Planner planner(installed, runtime);
        LoadPlan result;
        for (const auto& [uuid, mod] : installed)
        {
            if (!mod.Info.AlwaysActive && !preferences.IsEnabled(uuid, mod.Info.DefaultEnabled))
            {
                continue;
            }
            if (const std::optional<std::string> problem = planner.Add(mod))
            {
                result.Problems.emplace(uuid, *problem);
            }
        }
        result.Order = planner.Take();
        return result;
    }

    bool LoadOrder::Loads(const LoadPlan& plan, const std::string& uuid)
    {
        return std::ranges::any_of(plan.Order, [&uuid](const InstalledMod* mod)
        {
            return mod->Info.UUID == uuid;
        });
    }
}
