#include <foundry/graphics/FrameGraph.hpp>

#include <algorithm>
#include <unordered_map>

namespace foundry::graphics
{
    bool FrameGraph::Compile(std::span<const FramePass> passes, std::span<const Identifier> inputs, std::span<const Identifier> outputs)
    {
        // Index zero denotes an import. A resource's writer changes with each assignment.
        struct Resource
        {
            std::size_t Writer = 0;
            std::vector<std::size_t> Readers;
        };

        struct Dependencies
        {
            std::vector<std::size_t> Required;
            std::vector<std::size_t> Ordering;
        };

        std::unordered_map<Identifier, Resource> resources;
        std::unordered_map<Identifier, std::size_t> names;
        for (auto input : inputs)
        {
            if (!input || !names.emplace(input, 0).second)
                return false;
            resources.try_emplace(input);
        }
        for (std::size_t i = 0; i < passes.size(); ++i)
            if (!passes[i].Name || !names.emplace(passes[i].Name, i + 1).second)
                return false;

        std::vector<Dependencies> edges(passes.size() + 1);
        for (std::size_t i = 1; i <= passes.size(); ++i)
        {
            const auto& pass = passes[i - 1];
            auto& dependencies = edges[i];
            for (auto name : pass.After)
            {
                if (!name)
                    continue;
                const auto found = names.find(name);
                if (found == names.end())
                    return false;
                dependencies.Required.push_back(found->second);
            }
            for (auto name : pass.Reads)
            {
                if (!name)
                    continue;
                const auto found = resources.find(name);
                if (found == resources.end())
                    return false;
                dependencies.Required.push_back(found->second.Writer);
                found->second.Readers.push_back(i);
            }
            for (auto name : pass.Writes)
            {
                if (!name)
                    continue;
                if (const auto found = names.find(name); found != names.end() && found->second)
                    return false;
                auto& resource = resources[name];
                if (resource.Writer == i)
                    return false;
                // Overwrites wait for prior accesses without keeping obsolete results alive.
                dependencies.Ordering.push_back(resource.Writer);
                for (auto reader : resource.Readers)
                    if (reader != i)
                        dependencies.Ordering.push_back(reader);
                resource.Readers.clear();
                resource.Writer = i;
            }
        }

        std::vector<bool> live(edges.size(), outputs.empty());
        std::vector<std::size_t> pending;
        for (auto output : outputs)
        {
            if (const auto resource = resources.find(output); resource != resources.end())
                pending.push_back(resource->second.Writer);
            else if (const auto operation = names.find(output); operation != names.end())
                pending.push_back(operation->second);
            else
                return false;
        }
        while (!pending.empty())
        {
            const auto index = pending.back();
            pending.pop_back();
            if (live[index])
                continue;
            live[index] = true;
            for (auto dependency : edges[index].Required)
                pending.push_back(dependency);
        }

        FrameGraph next;
        next.order.reserve(passes.size());
        std::vector<bool> ready(edges.size());
        ready[0] = true;
        // Validate the entire graph, including paths omitted by this output selection.
        for (std::size_t count = 0; count < passes.size(); ++count)
        {
            std::size_t selected = 0;
            for (std::size_t i = 1; i <= passes.size(); ++i)
            {
                if (ready[i])
                    continue;
                const auto& pass = passes[i - 1];
                if (selected && std::pair(pass.Stage, pass.Name) >= std::pair(passes[selected - 1].Stage, passes[selected - 1].Name))
                    continue;
                const auto satisfied = [&](std::size_t dependency)
                {
                    return ready[dependency] && (!dependency || passes[dependency - 1].Stage <= pass.Stage);
                };
                if (std::ranges::all_of(edges[i].Required, satisfied) && std::ranges::all_of(edges[i].Ordering, satisfied))
                    selected = i;
            }
            if (!selected)
                return false;
            ready[selected] = true;
            if (!live[selected])
                continue;
            const auto& pass = passes[selected - 1];
            if (next.stages.empty() || next.stages.back().Stage != pass.Stage)
                next.stages.push_back({ pass.Stage, next.order.size(), 0 });
            ++next.stages.back().Count;
            next.order.push_back(pass.Name);
        }
        *this = std::move(next);
        return true;
    }

    std::span<const Identifier> FrameGraph::GetStage(std::uint32_t stage) const noexcept
    {
        const auto it = std::ranges::lower_bound(stages, stage, {}, &Range::Stage);
        if (it == stages.end() || it->Stage != stage)
            return {};
        return std::span(order).subspan(it->Begin, it->Count);
    }
}
