#include <foundry/graphics/FrameGraph.hpp>

#include <algorithm>
#include <unordered_map>

namespace foundry::graphics
{
    bool FrameGraph::Compile(std::span<const FramePass> passes, std::span<const Identifier> inputs)
    {
        // Slot zero represents both external inputs and unused dependency slots.
        std::unordered_map<Identifier, std::size_t> names;
        for (auto input : inputs)
            if (!input || !names.emplace(input, 0).second)
                return false;
        for (std::size_t i = 0; i < passes.size(); ++i)
            if (!passes[i].Name || !names.emplace(passes[i].Name, i + 1).second)
                return false;

        using Dependencies = std::array<std::size_t, std::tuple_size_v<decltype(FramePass::After)>>;
        std::vector<Dependencies> dependencies(passes.size());
        for (std::size_t i = 0; i < passes.size(); ++i)
        {
            const auto& pass = passes[i];
            for (std::size_t j = 0; j < pass.After.size(); ++j)
            {
                if (!pass.After[j])
                    continue;
                const auto found = names.find(pass.After[j]);
                if (found == names.end() || (found->second && passes[found->second - 1].Stage > pass.Stage))
                    return false;
                dependencies[i][j] = found->second;
            }
        }

        FrameGraph next;
        next.order.reserve(passes.size());
        std::vector<bool> ready(passes.size() + 1);
        ready[0] = true;
        while (next.order.size() < passes.size())
        {
            auto selected = passes.size();
            for (std::size_t i = 0; i < passes.size(); ++i)
            {
                if (ready[i + 1])
                    continue;
                if (selected != passes.size() && std::pair(passes[i].Stage, passes[i].Name) >= std::pair(passes[selected].Stage, passes[selected].Name))
                    continue;
                if (std::ranges::all_of(dependencies[i], [&](auto slot)
                {
                    return ready[slot];
                }))
                    selected = i;
            }
            if (selected == passes.size())
                return false;
            ready[selected + 1] = true;
            const auto& pass = passes[selected];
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
