#include <foundry/graphics/FilterGraph.hpp>
#include <foundry/graphics/FrameGraph.hpp>

#include <algorithm>
#include <unordered_map>
#include <utility>

namespace foundry::graphics
{
    using namespace host::render;

    namespace
    {
        /// Texture slot to physical or logical image index, with zero unbound.
        using Sources = std::array<std::size_t, binding::TextureSlots>;

        /// A single scheduled draw.
        struct Step
        {
            std::size_t Pass;      ///< Original declaration index.
            Sources Reads;         ///< Physical source slots.
            std::size_t Write = 0; ///< Pool slot, zero for the selected destination.
        };

        /// One reachable subgraph in dependency order.
        struct Schedule
        {
            std::vector<std::size_t> Order;   ///< Live declarations for independent command recording.
            Identifier Output;                ///< Terminal pass.
            std::vector<Step> Steps;          ///< Draws after lifetime allocation.
            std::vector<std::size_t> Imports; ///< Required external slots.
        };

        /// One attachment shared across compatible lifetimes and schedules.
        struct Slot
        {
            std::uint32_t Divisor; ///< Zero excludes preserved imports from reuse.
            TargetHandle Image;    ///< Borrowed for this execution.
            std::size_t Index = 0; ///< Physical ordinal within the resolution class.
        };

        /// @param size Full scene dimensions.
        /// @param divisor Positive linear reduction.
        /// @return Attachment extent, including the last texel at small resolutions.
        Extent Reduce(Extent size, std::uint32_t divisor)
        {
            return { std::max(1u, size.Width / divisor), std::max(1u, size.Height / divisor) };
        }
    }

    /// Storage shared by mutually exclusive schedules on one recording stream.
    struct FilterGraph::Plan
    {
        std::size_t FirstTransient;      ///< Slot zero and imported slots precede the pool.
        std::vector<FilterPass> Passes;  ///< Static program and extent descriptions.
        std::vector<Schedule> Schedules; ///< One per selectable result.
        std::vector<Slot> Slots;         ///< Borrowed and owned images.

        /// @param inputs External image declarations.
        /// @param passes Pass declarations.
        Plan(std::span<const FilterInput> inputs, std::span<const FilterPass> passes) :
            FirstTransient(inputs.size() + 1),
            Passes(passes.begin(), passes.end())
        {
            Slots.push_back({});
            for (const auto& input : inputs)
                Slots.push_back({ input.ReuseDivisor, {} });
        }

        /// @param root Logical output index.
        /// @param order All passes in dependency order, indexed after the imports.
        /// @param sources Logical dependencies in shader slot order.
        void ScheduleOutput(std::size_t root, std::span<const std::size_t> order, std::span<const Sources> sources)
        {
            auto& schedule = Schedules.emplace_back();
            schedule.Output = Passes[root - FirstTransient].Name;
            std::vector<std::size_t> last(sources.size());
            last[root] = order.size() + 1;
            for (std::size_t i = order.size(); i > 0; --i)
            {
                const auto index = order[i - 1];
                if (last[index])
                    for (auto read : sources[index])
                        if (read && !last[read])
                            last[read] = i;
            }

            std::vector<std::size_t> physical(sources.size());
            std::vector<std::size_t> busy(Slots.size());
            for (std::size_t i = 1; i < FirstTransient; ++i)
            {
                physical[i] = i;
                busy[i] = last[i];
                if (last[i])
                    schedule.Imports.push_back(i);
            }
            for (std::size_t i = 1; i <= order.size(); ++i)
            {
                const auto index = order[i - 1];
                if (!last[index])
                    continue;
                auto& step = schedule.Steps.emplace_back();
                step.Pass = index - FirstTransient;
                schedule.Order.push_back(step.Pass);
                for (std::size_t j = 0; j < step.Reads.size(); ++j)
                    step.Reads[j] = physical[sources[index][j]];
                if (index == root)
                    break;

                const auto divisor = Passes[step.Pass].Divisor;
                std::size_t slot = 1;
                while (slot < Slots.size() && (Slots[slot].Divisor != divisor || busy[slot] >= i))
                    ++slot;
                if (slot == Slots.size())
                {
                    const auto peers = std::span(Slots).subspan(FirstTransient);
                    Slots.push_back({ divisor, {}, static_cast<std::size_t>(std::ranges::count(peers, divisor, &Slot::Divisor)) });
                    busy.push_back(0);
                }
                // A disposable import with no live reads is scratch from the start.
                if (slot < FirstTransient && !busy[slot])
                    schedule.Imports.push_back(slot);
                busy[slot] = last[index];
                physical[index] = step.Write = slot;
            }
        }
    };

    FilterGraph::FilterGraph(Renderer& renderer) noexcept :
        recorder(renderer)
    {
    }

    FilterGraph::~FilterGraph() = default;

    bool FilterGraph::Compile(std::span<const FilterInput> inputs, std::span<const FilterPass> passes, std::span<const Identifier> outputs)
    {
        if (outputs.empty())
            return false;
        std::vector<Identifier> imports;
        std::vector<FramePass> nodes;
        for (const auto& input : inputs)
            imports.push_back(input.Name);
        for (const auto& pass : passes)
        {
            if (!pass.Fragment || !pass.Divisor)
                return false;
            nodes.push_back({ pass.Name, pass.Reads });
        }
        FrameGraph graph;
        if (!graph.Compile(nodes, imports))
            return false;

        auto next = std::make_unique<Plan>(inputs, passes);
        std::unordered_map<Identifier, std::size_t> names;
        for (auto input : imports)
            names.emplace(input, names.size() + 1);
        for (const auto& node : nodes)
            names.emplace(node.Name, names.size() + 1);

        const auto first = next->FirstTransient;
        std::vector<Sources> sources(names.size() + 1);
        std::vector<std::size_t> order;
        for (auto name : graph.GetStage(0))
        {
            const auto index = names.at(name);
            order.push_back(index);
            const auto& reads = passes[index - first].Reads;
            for (std::size_t j = 0; j < reads.size(); ++j)
                if (reads[j])
                    sources[index][j] = names.at(reads[j]);
        }
        for (const auto output : outputs)
        {
            const auto found = names.find(output);
            if (found == names.end() || found->second < first || std::ranges::find(next->Schedules, output, &Schedule::Output) != next->Schedules.end())
                return false;
            next->ScheduleOutput(found->second, order, sources);
        }
        plan = std::move(next);
        return true;
    }

    std::span<const std::size_t> FilterGraph::GetOrder(Identifier output) const noexcept
    {
        if (!plan)
            return {};
        const auto schedule = std::ranges::find(plan->Schedules, output, &Schedule::Output);
        if (schedule == plan->Schedules.end())
            return {};
        return schedule->Order;
    }

    bool FilterGraph::Reads(Identifier output, std::size_t input) const noexcept
    {
        if (!plan || input >= plan->FirstTransient - 1)
            return false;
        const auto schedule = std::ranges::find(plan->Schedules, output, &Schedule::Output);
        return schedule != plan->Schedules.end() && std::ranges::contains(schedule->Imports, input + 1);
    }

    bool FilterGraph::Record(FrameSurface& surface, const FilterRun& run)
    {
        if (!plan || &surface.GetRenderer() != &recorder || !run.Vertex || run.Inputs.size() + 1 != plan->FirstTransient ||
            (!run.Parameters.empty() && run.Parameters.size() != plan->Passes.size()))
            return false;
        const auto schedule = std::ranges::find(plan->Schedules, run.Output, &Schedule::Output);
        if (schedule == plan->Schedules.end())
            return false;

        auto& slots = plan->Slots;
        for (auto slot : schedule->Imports)
        {
            auto image = run.Inputs[slot - 1];
            if (!image || (slots[slot].Divisor && std::ranges::count(run.Inputs, image) > 1))
                return false;
            slots[slot].Image = image;
        }
        const auto& terminal = schedule->Steps.back();
        if (!run.Destination && plan->Passes[terminal.Pass].Divisor != 1)
            return false;
        const auto size = run.Destination ? run.Size : surface.Begin();
        if (!size.Width || !size.Height)
            return false;
        const auto* scene = run.Destination ? nullptr : recorder.GetCurrentPass();
        const auto isAttachment = [&](std::size_t slot)
        {
            if (!slot || slot >= plan->FirstTransient)
                return false;
            const auto image = slots[slot].Image;
            if (!scene)
                return image == run.Destination;
            return image == scene->Color || image == scene->Depth || image == scene->Material || image == scene->Velocity;
        };
        if (run.Replace ? (run.Destination || run.Blend.Enable) : std::ranges::any_of(terminal.Reads, isAttachment))
            return false;

        const auto format = surface.GetColorFormat();
        // Acquire the whole live set before changing attachments or issuing the first draw.
        for (const auto& step : schedule->Steps)
        {
            // Never borrow a destination attachment as disposable scratch.
            if (isAttachment(step.Write))
                return false;
            auto& slot = slots[step.Write];
            if (step.Write >= plan->FirstTransient)
            {
                slot.Image = surface.GetTransient(Reduce(size, slot.Divisor), slot.Divisor, slot.Index);
                if (!slot.Image)
                    return false;
            }
        }

        for (const auto& step : schedule->Steps)
        {
            const auto& pass = plan->Passes[step.Pass];
            const auto extent = Reduce(size, pass.Divisor);
            const auto target = step.Write ? slots[step.Write].Image : run.Destination;
            std::array<TargetHandle, binding::TextureSlots> reads;
            std::ranges::transform(step.Reads, reads.begin(), [&](auto index)
            {
                return slots[index].Image;
            });
            if (target)
                recorder.BeginPass(target, {}, extent, false, {}, {}, {}, reads);
            else if (run.Replace)
            {
                if (!surface.BeginReplacement(reads))
                    return false;
            }
            else
                surface.Begin();

            DrawCall call;
            call.Count = 3;
            call.Pipeline.VertexShader = run.Vertex;
            call.Pipeline.FragmentShader = pass.Fragment;
            call.Pipeline.ColorFormat = format;
            call.Pipeline.DepthFormat = target || run.Replace ? Format::Unknown : Format::Depth24Stencil8;
            if (!step.Write)
                call.Pipeline.Blend = run.Blend;
            call.State.Viewport = call.State.Scissor = { 0, 0, extent.Width, extent.Height };
            if (!run.Parameters.empty())
            {
                call.VertexUniforms = run.Parameters[step.Pass].Vertex;
                call.FragmentUniforms = run.Parameters[step.Pass].Fragment;
            }
            for (std::size_t i = 0; i < step.Reads.size(); ++i)
            {
                auto& texture = call.Textures[i];
                texture.Target = reads[i];
                texture.Sampler.U = texture.Sampler.V = AddressMode::ClampToEdge;
            }
            recorder.Draw(call);
        }
        if (run.Replace)
            surface.Begin();
        return true;
    }
}
