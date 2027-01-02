#include <foundry/graphics/FilterGraph.hpp>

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
            Identifier Output;                ///< Terminal pass.
            std::vector<Step> Steps;          ///< Draws after lifetime allocation.
            std::vector<std::size_t> Imports; ///< Required external slots.
        };

        /// One attachment shared across compatible lifetimes and schedules.
        struct Slot
        {
            std::uint32_t Divisor; ///< Zero excludes preserved imports from reuse.
            TargetHandle Image;    ///< Owned for transient slots only.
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
        Renderer& Device;                ///< Recorder for retirement.
        std::size_t FirstTransient;      ///< Slot zero and imported slots precede the pool.
        std::vector<FilterPass> Passes;  ///< Static program and extent descriptions.
        std::vector<Schedule> Schedules; ///< One per selectable result.
        std::vector<Slot> Slots;         ///< Borrowed and owned images.
        Extent Size;                     ///< Current pool resolution.
        Format Color = Format::Unknown;  ///< Current pool precision.

        /// @param device Recorder for the lifetime of the plan.
        /// @param inputs External image declarations.
        /// @param passes Pass declarations.
        Plan(Renderer& device, std::span<const FilterInput> inputs, std::span<const FilterPass> passes) :
            Device(device),
            FirstTransient(inputs.size() + 1),
            Passes(passes.begin(), passes.end())
        {
            Slots.push_back({});
            for (const auto& input : inputs)
                Slots.push_back({ input.ReuseDivisor, {} });
        }

        /// Retire the pool with its last recorded uses.
        ~Plan()
        {
            Release();
        }

        /// Leave external images with their owners.
        void Release()
        {
            for (auto& slot : std::span(Slots).subspan(FirstTransient))
                Device.DestroyTarget(std::exchange(slot.Image, {}));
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
                    Slots.push_back({ divisor, {} });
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
        auto next = std::make_unique<Plan>(recorder, inputs, passes);
        std::unordered_map<Identifier, std::size_t> names;
        for (const auto& input : inputs)
            if (!input.Name || !names.emplace(input.Name, names.size() + 1).second)
                return false;
        for (const auto& pass : passes)
            if (!pass.Name || !pass.Fragment || !pass.Divisor || !names.emplace(pass.Name, names.size() + 1).second)
                return false;

        const auto first = next->FirstTransient;
        std::vector<Sources> sources(names.size() + 1);
        for (std::size_t i = first; i < sources.size(); ++i)
        {
            const auto& reads = passes[i - first].Reads;
            for (std::size_t j = 0; j < reads.size(); ++j)
            {
                if (!reads[j])
                    continue;
                const auto found = names.find(reads[j]);
                if (found == names.end())
                    return false;
                sources[i][j] = found->second;
            }
        }

        // Stable tie breaking makes the schedule independent of registration order.
        std::vector<std::size_t> order;
        std::vector<bool> ready(sources.size());
        std::fill_n(ready.begin(), first, true);
        while (order.size() < passes.size())
        {
            std::size_t selected = 0;
            for (std::size_t i = first; i < sources.size(); ++i)
                if (!ready[i] && (!selected || passes[i - first].Name < passes[selected - first].Name) &&
                    std::ranges::all_of(sources[i], [&](auto read)
                {
                    return ready[read];
                }))
                    selected = i;
            if (!selected)
                return false;
            ready[selected] = true;
            order.push_back(selected);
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
        if (std::ranges::any_of(terminal.Reads, isAttachment))
            return false;

        const auto format = surface.GetColorFormat();
        if (size != plan->Size || format != plan->Color)
        {
            plan->Release();
            plan->Size = size;
            plan->Color = format;
        }
        // Acquire the whole live set before changing attachments or issuing the first draw.
        for (const auto& step : schedule->Steps)
        {
            // Never borrow a destination attachment as disposable scratch.
            if (isAttachment(step.Write))
                return false;
            auto& slot = slots[step.Write];
            if (step.Write && !slot.Image)
            {
                slot.Image = recorder.CreateTarget({ Reduce(size, slot.Divisor), format });
                if (!slot.Image)
                    return false;
            }
        }

        for (const auto& step : schedule->Steps)
        {
            const auto& pass = plan->Passes[step.Pass];
            const auto extent = Reduce(size, pass.Divisor);
            const auto target = step.Write ? slots[step.Write].Image : run.Destination;
            if (target)
                recorder.BeginPass(target, {}, extent, false);
            else
                surface.Begin();

            DrawCall call;
            call.Count = 3;
            call.Pipeline.VertexShader = run.Vertex;
            call.Pipeline.FragmentShader = pass.Fragment;
            call.Pipeline.ColorFormat = format;
            call.Pipeline.DepthFormat = target ? Format::Unknown : Format::Depth24Stencil8;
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
                texture.Target = slots[step.Reads[i]].Image;
                texture.Sampler.U = texture.Sampler.V = AddressMode::ClampToEdge;
            }
            recorder.Draw(call);
        }
        return true;
    }
}
