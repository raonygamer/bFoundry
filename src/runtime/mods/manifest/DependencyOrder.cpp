#include "runtime/mods/manifest/DependencyOrder.hpp"
#include <algorithm>
#include <set>

namespace mods
{
    namespace
    {
        using Edges = std::map<std::string, std::vector<std::string>>;

        bool reaches(const Edges& edges, const std::string& from, const std::string& target, std::set<std::string>& visited)
        {
            if (from == target)
                return true;
            if (!visited.insert(from).second)
                return false;
            for (auto& dep : edges.at(from))
                if (reaches(edges, dep, target, visited))
                    return true;
            return false;
        }

        void visit(const std::string& id, const Edges& edges, std::set<std::string>& seen, std::vector<std::string>& order)
        {
            if (!seen.insert(id).second)
                return;
            for (const auto& dep : edges.at(id)) visit(dep, edges, seen, order);
            order.push_back(id);
        }
    }

    LoadPlan plan(const std::map<std::string, const Manifest*>& available, const std::string& runtime, const std::set<std::string>& bundles)
    {
        LoadPlan plan;
        Edges edges, optional;
        for (auto& [id, mod] : available)
        {
            auto& required = edges[id];
            for (const auto& dep : mod->Dependencies)
            {
                auto it = available.find(dep.Reference);
                if (it == available.end() || !matches(dep.Versions, it->second->Version))
                {
                    if (!dep.Optional)
                        plan.Errors[id] = "requires " + dep.Reference + " " + dep.Expression;
                }
                else
                {
                    (dep.Optional ? optional[id] : required).push_back(dep.Reference);
                }
            }
        }
        // Resolve hard constraints before admitting any optional ordering edge.
        std::set<std::string> visited;
        for (auto& [id, deps] : edges)
        {
            for (auto& dep : deps)
            {
                visited.clear();
                if (reaches(edges, dep, id, visited))
                {
                    plan.Errors[id] = "required dependency cycle through " + dep;
                    break;
                }
            }
        }
        visited.clear();
        for (auto& [id, deps] : edges) visit(id, edges, visited, plan.Order);
        for (const auto& id : plan.Order)
        {
            if (plan.Errors.contains(id))
                continue;
            for (const auto& dep : edges.at(id))
                if (plan.Errors.contains(dep))
                {
                    plan.Errors[id] = "unavailable dependency " + dep;
                    break;
                }
        }
        std::map<std::string, unsigned> phase;
        for (const auto& [id, deps] : edges) phase[id] = id == runtime ? 0 : bundles.contains(id) ? 1
                                                                                                  : 2;
        for (auto i = plan.Order.rbegin(); i != plan.Order.rend(); ++i)
            for (const auto& dependency : edges.at(*i))
                phase.at(dependency) = std::min(phase.at(dependency), phase.at(*i));
        for (auto& [id, deps] : optional)
        {
            if (plan.Errors.contains(id))
                continue;
            for (const auto& dep : deps)
            {
                visited.clear();
                if (phase.at(dep) <= phase.at(id) && !plan.Errors.contains(dep) && !reaches(edges, dep, id, visited))
                    edges.at(id).push_back(dep);
            }
        }
        plan.Order.clear();
        visited.clear();
        for (auto& [id, error] : plan.Errors) visited.insert(id);
        for (auto& [id, deps] : edges) visit(id, edges, visited, plan.Order);
        std::stable_sort(plan.Order.begin(), plan.Order.end(), [&](const auto& left, const auto& right)
        {
            return phase.at(left) < phase.at(right);
        });
        return plan;
    }
}
