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
            DrawCall Draw;         ///< Recorded state and constants with late-bound image slots.
            Extent Size;           ///< Raster dimensions computed during packet preparation.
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
        Schedule* Prepared = nullptr;    ///< Pending submission, invalidated by the next edit or recording.
        TargetHandle Destination;        ///< Borrowed final image, empty to resume the scene.
        Extent Size;                     ///< Reference dimensions at preparation.
        bool Replace = false;            ///< Resolve into a separate scene colour attachment.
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
                step.Draw.Count = 3;
                step.Draw.Pipeline.FragmentShader = Passes[step.Pass].Fragment;
                for (auto& texture : step.Draw.Textures)
                    texture.Sampler.U = texture.Sampler.V = AddressMode::ClampToEdge;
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
        return Execute(surface, run.Inputs, &run);
    }

    bool FilterGraph::Prepare(const FilterRun& run)
    {
        if (!plan)
            return false;
        plan->Prepared = nullptr;
        if (!run.Vertex || !run.Size.Width || !run.Size.Height || !run.Inputs.empty() ||
            (run.Replace && (run.Destination || run.Blend.Enable)) ||
            (!run.Parameters.empty() && run.Parameters.size() != plan->Passes.size()))
            return false;
        const auto schedule = std::ranges::find(plan->Schedules, run.Output, &Schedule::Output);
        if (schedule == plan->Schedules.end() || (!run.Destination && plan->Passes[schedule->Steps.back().Pass].Divisor != 1))
            return false;

        for (auto& step : schedule->Steps)
        {
            const auto size = Reduce(run.Size, plan->Passes[step.Pass].Divisor);
            step.Size = size;
            auto& call = step.Draw;
            call.Pipeline.VertexShader = run.Vertex;
            call.Pipeline.DepthFormat = step.Write || run.Destination || run.Replace ? Format::Unknown : Format::Depth24Stencil8;
            if (!step.Write)
                call.Pipeline.Blend = run.Blend;
            call.State.Viewport = call.State.Scissor = { 0, 0, size.Width, size.Height };
            const auto block = run.Parameters.empty() ? FilterParameters{} : run.Parameters[step.Pass];
            call.VertexUniforms = block.Vertex;
            call.FragmentUniforms = block.Fragment;
        }
        plan->Prepared = &*schedule;
        plan->Destination = run.Destination;
        plan->Replace = run.Replace;
        plan->Size = run.Size;
        return true;
    }

    bool FilterGraph::Submit(FrameSurface& surface, std::span<const TargetHandle> inputs)
    {
        return Execute(surface, inputs, nullptr);
    }

    bool FilterGraph::Execute(FrameSurface& surface, std::span<const TargetHandle> inputs, const FilterRun* immediate)
    {
        if (!plan)
            return false;
        auto* schedule = std::exchange(plan->Prepared, nullptr);
        if (&surface.GetRenderer() != &recorder || inputs.size() + 1 != plan->FirstTransient)
            return false;
        if (immediate)
        {
            auto request = *immediate;
            request.Inputs = {};
            if (!request.Destination)
                request.Size = surface.Begin();
            if (!Prepare(request))
                return false;
            schedule = std::exchange(plan->Prepared, nullptr);
        }
        else if (!schedule || (!plan->Destination && surface.Begin() != plan->Size))
            return false;
        auto& slots = plan->Slots;
        for (auto slot : schedule->Imports)
        {
            auto image = inputs[slot - 1];
            if (!image || (slots[slot].Divisor && std::ranges::count(inputs, image) > 1))
                return false;
            slots[slot].Image = image;
        }
        const auto& terminal = schedule->Steps.back();
        const auto* scene = plan->Destination ? nullptr : recorder.GetCurrentPass();
        const auto isAttachment = [&](std::size_t slot)
        {
            if (!slot || slot >= plan->FirstTransient)
                return false;
            const auto image = slots[slot].Image;
            if (!scene)
                return image == plan->Destination;
            return image == scene->Color || image == scene->Depth || image == scene->Material || image == scene->Velocity;
        };
        if (!plan->Replace && std::ranges::any_of(terminal.Reads, isAttachment))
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
                slot.Image = surface.GetTransient(step.Size, slot.Divisor, slot.Index);
                if (!slot.Image)
                    return false;
            }
        }

        for (auto& step : schedule->Steps)
        {
            const auto target = step.Write ? slots[step.Write].Image : plan->Destination;
            std::array<TargetHandle, binding::TextureSlots> reads;
            std::ranges::transform(step.Reads, reads.begin(), [&](auto index)
            {
                return slots[index].Image;
            });
            if (target)
                recorder.BeginPass(target, {}, step.Size, false, {}, {}, {}, reads);
            else if (plan->Replace)
            {
                if (!surface.BeginReplacement(reads))
                    return false;
            }
            else
                surface.Begin();

            step.Draw.Pipeline.ColorFormat = format;
            for (std::size_t i = 0; i < reads.size(); ++i)
                step.Draw.Textures[i].Target = reads[i];
            recorder.Draw(step.Draw);
            step.Draw.VertexUniforms = {};
            step.Draw.FragmentUniforms = {};
        }
        if (plan->Replace)
            surface.Begin();
        return true;
    }
}
