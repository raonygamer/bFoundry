#include <foundry/graphics/FilterStack.hpp>

#include <foundry/Logger.hpp>

#include <algorithm>
#include <atomic>
#include <thread>
#include <unordered_map>

namespace foundry::graphics
{
    using namespace host::render;

    namespace
    {
        /// Stable shader input slots resolved when registering a layer.
        constexpr std::array Inputs = { FilterInput{ SceneColor }, FilterInput{ SceneDepth }, FilterInput{ SceneVelocity } };

        /// One graph compiled and owned by the runtime until its provider withdraws.
        struct Layer
        {
            FilterProvider& Source;                   ///< Callbacks valid until the worker drains.
            std::int32_t Order;                       ///< Stable registration priority.
            Identifier After;                         ///< Scene boundary.
            Identifier Output;                        ///< Selected result.
            ShaderHandle Vertex;                      ///< Borrowed shader.
            FilterGraph Graph;                        ///< Reachable operations and scratch lifetimes.
            std::vector<FilterBlock> Blocks;          ///< Per-live-pass storage, empty for static layers.
            std::vector<FilterParameters> Parameters; ///< Views of the finished constant blocks.
            std::atomic<bool> Ready = true;           ///< Publishes this layer independently.
            bool Enabled = false;                     ///< Requested at admission, immutable while the worker runs.
            bool Failed = false;                      ///< Suppress callbacks after an exception.
            bool Warned = false;                      ///< Suppress repeated recording failures.
            bool Motion = false;                      ///< Reachable velocity read.

            /// @param recorder Shared recording stream.
            /// @param source Registration owner.
            /// @param order Registration priority.
            /// @param layer Borrowed declarations.
            Layer(Renderer& recorder, FilterProvider& source, std::int32_t order, const FilterLayer& layer) :
                Source(source),
                Order(order),
                After(layer.After),
                Output(layer.Output),
                Vertex(layer.Vertex),
                Graph(recorder)
            {
            }

            /// @param layer Description copied at registration.
            /// @return Whether a full-size result can be recorded.
            bool Compile(const FilterLayer& layer)
            {
                if (!Vertex || !Graph.Compile(Inputs, layer.Passes, std::array{ Output }))
                    return false;
                const auto order = Graph.GetOrder(Output);
                if (order.empty() || layer.Passes[order.back()].Divisor != 1)
                    return false;
                Motion = Graph.Reads(Output, 2);
                if (layer.Dynamic)
                {
                    Parameters.resize(layer.Passes.size());
                    for (auto pass : order)
                        Blocks.push_back({ layer.Passes[pass].Name, {}, {} });
                }
                return true;
            }

            /// @param picture Immutable input snapshot. No renderer calls on this thread.
            void Record(const FilterFrame& picture)
            {
                try
                {
                    Source.Record(picture, Blocks);
                    const auto order = Graph.GetOrder(Output);
                    for (std::size_t i = 0; i < order.size(); ++i)
                        Parameters[order[i]] = { { Blocks[i].Vertex }, { Blocks[i].Fragment } };
                    Failed = !Graph.Prepare({ .Output = Output, .Vertex = Vertex, .Inputs = {}, .Parameters = Parameters, .Size = picture.Size, .Replace = true });
                }
                catch (...)
                {
                    Failed = true;
                    Logger::Warn("graphics: filter {} recording failed", Output.Value);
                }
                Ready.store(true, std::memory_order_release);
                Ready.notify_one();
            }
        };

        /// One immutable traversal and its recording order, rebuilt only on registration changes.
        struct Variant
        {
            std::vector<ScenePass> Host;     ///< Native declarations shared by all registrations.
            std::vector<Identifier> Imports; ///< Available before the first stage.
            std::vector<Identifier> Results; ///< Required at the end of the scene.
            FrameGraph Graph;                ///< Combined host operations and layer outputs.
            std::vector<Layer*> Order;       ///< Live layers in consumption order.

            /// @param layers All registered layers in stable priority order.
            /// @param adding Newly registered provider whose dependencies must all resolve.
            /// @return Whether both host and provider operations form a valid traversal.
            bool Compile(std::span<const std::unique_ptr<Layer>> layers, const FilterProvider* adding)
            {
                std::vector<FramePass> passes;
                std::unordered_map<Identifier, Layer*> outputs;
                std::unordered_map<Identifier, Identifier> tails;
                for (const auto& layer : layers)
                    if (!outputs.emplace(layer->Output, layer.get()).second)
                        return false;
                // Expand each colour chain in priority order. A layer naming another layer
                // follows it before the next sibling. Missing providers leave dormant branches.
                std::vector<Layer*> pending;
                const auto append = [&](Identifier after)
                {
                    for (auto it = layers.rbegin(); it != layers.rend(); ++it)
                        if ((*it)->After == after)
                            pending.push_back(it->get());
                };
                for (const auto& host : Host)
                {
                    if (outputs.contains(host.Node.Name))
                        return false;
                    passes.push_back(host.Node);
                    if (!host.PublishesColor)
                        continue;
                    auto tail = host.Node.Name;
                    append(tail);
                    while (!pending.empty())
                    {
                        const auto* layer = pending.back();
                        pending.pop_back();
                        auto& node = passes.emplace_back();
                        node.Name = layer->Output;
                        node.Stage = host.Node.Stage;
                        node.After[0] = tail;
                        node.Writes[0] = SceneColor;
                        // Disabled filters preserve the incoming colour, including a full overwrite.
                        node.Reads[0] = SceneColor;
                        if (layer->Graph.Reads(layer->Output, 1))
                            node.Reads[1] = SceneDepth;
                        if (layer->Motion)
                            node.Reads[2] = SceneVelocity;
                        tail = layer->Output;
                        append(tail);
                    }
                    if (tail != host.Node.Name)
                        tails.emplace(host.Node.Name, tail);
                }
                // Native consumers see the final scene colour for each incoming dependency.
                for (auto& pass : passes)
                    if (!outputs.contains(pass.Name))
                        for (auto& input : pass.After)
                            if (const auto it = tails.find(input); it != tails.end())
                                input = it->second;

                if (!Graph.Compile(passes, Imports, Results))
                    return false;
                std::vector<std::uint32_t> stages;
                for (const auto& host : Host)
                    if (!std::ranges::contains(stages, host.Node.Stage))
                        stages.push_back(host.Node.Stage);
                std::ranges::sort(stages);
                for (auto stage : stages)
                    for (auto id : Graph.GetStage(stage))
                        if (const auto it = outputs.find(id); it != outputs.end())
                            Order.push_back(it->second);
                return !adding || std::ranges::all_of(layers, [&](const auto& layer)
                {
                    return &layer->Source != adding || std::ranges::contains(Order, layer.get());
                });
            }
        };
    }

    /// At most one picture in flight. The renderer consumes each layer as soon as it is ready.
    struct FilterStack::State
    {
        /// Single batch shared between the recorder and its worker.
        enum class Task
        {
            Idle,   ///< No pending writes.
            Record, ///< Pass constants are being prepared.
            Stop    ///< Exit after the last batch.
        };

        Renderer& Recorder;                         ///< Shared device.
        std::vector<Variant> Variants;              ///< Host and provider schedules.
        std::span<Layer* const> Active;             ///< Current variant, valid until the next edit.
        std::vector<std::unique_ptr<Layer>> Layers; ///< Stable while recording.
        std::atomic<Task> Pending = Task::Idle;     ///< Work handoff.
        std::thread Worker;                         ///< Created only for dynamic providers.
        std::uint64_t Picture = 0;                  ///< Snapshot for this batch.
        Extent Size;                                ///< Dimensions at admission.
        bool Dynamic = false;                       ///< At least one requested callback in this picture.

        /// @param renderer Owning recorder.
        explicit State(Renderer& renderer) :
            Recorder(renderer)
        {
        }

        /// @param adding Provider being added, or null on withdrawal.
        /// @return Whether all variants compiled. Rejected registrations leave the previous graphs intact.
        bool Rebuild(const FilterProvider* adding)
        {
            std::vector<Variant> next;
            for (const auto& variant : Variants)
            {
                auto& replacement = next.emplace_back();
                replacement.Host = variant.Host;
                replacement.Imports = variant.Imports;
                replacement.Results = variant.Results;
                if (!replacement.Compile(Layers, adding))
                    return false;
                // Keep attachment points for downstream colour filters. An unavailable
                // motion layer passes through colour and has no recording callbacks.
                if (!Recorder.GetCapabilities().Velocity)
                    std::erase_if(replacement.Order, [](const auto* layer)
                    {
                        return layer->Motion;
                    });
            }
            Active = {};
            Size = {};
            Variants = std::move(next);
            return true;
        }

        /// Await the previous batch before editing its storage.
        void Drain()
        {
            Pending.wait(Task::Record, std::memory_order_acquire);
        }

        /// Stop the idle worker after the last dynamic registration.
        void Stop()
        {
            if (!Worker.joinable())
                return;
            Drain();
            Pending.store(Task::Stop, std::memory_order_release);
            Pending.notify_one();
            Worker.join();
            Pending.store(Task::Idle, std::memory_order_relaxed);
        }

        /// Publish each independent layer before advancing to the next.
        void Record()
        {
            for (auto* layer : Active)
                if (layer->Enabled && !layer->Blocks.empty())
                    layer->Record({ Picture, Size, layer->Output });
        }

        /// Keep a worker only while a schedule can execute dynamic work.
        void Update()
        {
            const bool dynamic = std::ranges::any_of(Variants, [](const auto& variant)
            {
                return std::ranges::any_of(variant.Order, [](const auto* layer)
                {
                    return !layer->Blocks.empty();
                });
            });
            if (!dynamic)
                Stop();
            else if (!Worker.joinable())
            {
                try
                {
                    Worker = std::thread([this]
                    {
                        for (;;)
                        {
                            Pending.wait(Task::Idle, std::memory_order_acquire);
                            if (Pending.load(std::memory_order_acquire) == Task::Stop)
                                return;
                            Record();
                            Pending.store(Task::Idle, std::memory_order_release);
                            Pending.notify_one();
                        }
                    });
                }
                catch (const std::system_error&)
                {
                    Logger::Warn("graphics: recording worker unavailable, using inline recording");
                }
            }
        }
    };

    bool FilterProvider::IsEnabled(std::uint64_t, Identifier) const
    {
        return true;
    }

    void FilterProvider::Record(const FilterFrame&, std::span<FilterBlock>)
    {
    }

    FilterStack::FilterStack(Renderer& renderer) :
        state(std::make_unique<State>(renderer))
    {
    }

    bool FilterStack::AddSchedule(std::span<const ScenePass> passes, std::span<const Identifier> inputs, std::span<const Identifier> outputs)
    {
        if (!state->Layers.empty() || passes.empty())
            return false;
        Variant variant;
        variant.Host.assign(passes.begin(), passes.end());
        variant.Imports.assign(inputs.begin(), inputs.end());
        variant.Results.assign(outputs.begin(), outputs.end());
        if (!variant.Compile({}, nullptr))
            return false;
        state->Variants.push_back(std::move(variant));
        return true;
    }

    std::span<const Identifier> FilterStack::GetStage(std::size_t variant, std::uint32_t stage) const noexcept
    {
        if (variant >= state->Variants.size())
            return {};
        return state->Variants[variant].Graph.GetStage(stage);
    }

    FilterStack::~FilterStack()
    {
        state->Stop();
    }

    bool FilterStack::Attach(FilterProvider& source, std::int32_t order)
    {
        auto& data = *state;
        data.Drain();
        if (std::ranges::any_of(data.Layers, [&](const auto& layer)
        {
            return &layer->Source == &source;
        }))
            return false;
        std::vector<std::unique_ptr<Layer>> pending;
        try
        {
            for (const auto& description : source.Describe())
            {
                if (!description.After || data.Variants.empty())
                    return false;
                auto& layer = pending.emplace_back(std::make_unique<Layer>(data.Recorder, source, order, description));
                if (!layer->Compile(description))
                    return false;
            }
        }
        catch (...)
        {
            return false;
        }
        if (pending.empty())
            return false;
        const auto position = std::ranges::upper_bound(data.Layers, order, {}, &Layer::Order);
        data.Layers.insert(position, std::make_move_iterator(pending.begin()), std::make_move_iterator(pending.end()));
        if (!data.Rebuild(&source))
        {
            std::erase_if(data.Layers, [&](const auto& layer)
            {
                return &layer->Source == &source;
            });
            return false;
        }
        data.Update();
        return true;
    }

    void FilterStack::Detach(FilterProvider& source)
    {
        state->Drain();
        std::erase_if(state->Layers, [&](const auto& layer)
        {
            return &layer->Source == &source;
        });
        // Removing a provider can only prune branches of a previously valid schedule.
        state->Rebuild(nullptr);
        state->Update();
    }

    bool FilterStack::IsEmpty() const noexcept
    {
        return state->Layers.empty();
    }

    bool FilterStack::Admit(std::uint64_t picture, std::size_t variant)
    {
        auto& data = *state;
        data.Drain();
        data.Picture = picture;
        data.Size = {};
        data.Active = {};
        data.Dynamic = false;
        if (variant >= data.Variants.size())
            return false;
        data.Active = data.Variants[variant].Order;
        bool motion = false;
        for (auto* layer : data.Active)
        {
            try
            {
                layer->Enabled = !layer->Failed && layer->Source.IsEnabled(picture, layer->Output);
            }
            catch (...)
            {
                layer->Enabled = false;
                layer->Failed = true;
                Logger::Warn("graphics: filter {} selection failed", layer->Output.Value);
            }
            motion |= layer->Enabled && layer->Motion;
            data.Dynamic |= layer->Enabled && !layer->Blocks.empty();
        }
        return motion;
    }

    void FilterStack::Begin(Extent size)
    {
        auto& data = *state;
        if (data.Size.Width || !size.Width || !size.Height)
            return;
        data.Size = size;
        if (!data.Dynamic)
            return;
        for (auto* layer : data.Active)
            if (layer->Enabled && !layer->Blocks.empty())
                layer->Ready.store(false, std::memory_order_relaxed);
        if (data.Worker.joinable())
        {
            data.Pending.store(State::Task::Record, std::memory_order_release);
            data.Pending.notify_one();
        }
        else
            data.Record();
    }

    void FilterStack::Apply(Identifier output, FrameSurface& surface)
    {
        if (!state->Size.Width || surface.GetPictureIndex() != state->Picture)
            return;
        const auto found = std::ranges::find(state->Active, output, &Layer::Output);
        if (found == state->Active.end() || !(*found)->Enabled)
            return;
        auto* layer = *found;
        const auto* pass = state->Recorder.GetCurrentPass();
        if (!pass || (layer->Motion && !pass->Velocity))
            return;
        if (!layer->Ready.load(std::memory_order_acquire))
            layer->Ready.wait(false, std::memory_order_acquire);
        if (layer->Failed)
            return;
        const std::array inputs = { pass->Color, pass->Depth, pass->Velocity };
        const bool submitted = layer->Blocks.empty() ? layer->Graph.Record(surface, { .Output = layer->Output, .Vertex = layer->Vertex, .Inputs = inputs, .Parameters = {}, .Replace = true }) : layer->Graph.Submit(surface, inputs);
        if (!submitted && !layer->Warned)
        {
            Logger::Warn("graphics: filter {} unavailable", layer->Output.Value);
            layer->Warned = true;
        }
    }
}
