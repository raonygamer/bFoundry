#include <foundry/graphics/Composition.hpp>
#include <foundry/graphics/FilterStack.hpp>
#include <foundry/graphics/Mesh.hpp>

#include <foundry/Logger.hpp>
#include <foundry/host/render/Renderer.hpp>

#include <algorithm>

namespace foundry::graphics
{
    /// Resources shared by all views for this recording stream.
    struct Composition::Resources
    {
        FilterStack Filters; ///< Registered schedules.
        MeshPrograms Meshes; ///< Borrowed shader handles and reusable state.

        /// @param recorder Device for all passes.
        explicit Resources(host::render::Renderer& recorder) :
            Filters(recorder)
        {
        }
    };

    FilterStack& Composition::GetFilters() noexcept
    {
        return resources->Filters;
    }

    MeshPrograms& Composition::GetMeshPrograms() noexcept
    {
        return resources->Meshes;
    }

    /// Registration state lives in the runtime and holds no module-owned deleters.
    struct Composition::Layer
    {
        /// A single registration on this view.
        struct Entry
        {
            Producer& Source;    ///< Callback owner until Detach returns.
            Provider Owner;      ///< Stable scope for this registration only.
            std::int32_t Order;  ///< Position relative to other producers.
            bool Enabled = true; ///< Suppress callbacks after a producer failure.

            /// @param source Borrowed callbacks.
            /// @param shared Host scene.
            /// @param order Stable ordering key.
            Entry(Producer& source, Scene& shared, std::int32_t order) :
                Source(source),
                Owner(shared),
                Order(order)
            {
            }
        };

        Identifier ID;                               ///< Stable camera identity.
        Scene Objects;                               ///< Poses and history for this camera only.
        std::vector<std::unique_ptr<Entry>> Entries; ///< Ordered once at registration.

        /// @param id Camera identity.
        /// @param recorder Device recording the scene.
        /// @param matrices Capacity of this view.
        /// @param meshes Shared state for built-in materials.
        Layer(Identifier id, host::render::Renderer& recorder, std::uint32_t matrices, MeshPrograms& meshes) :
            ID(id),
            Objects(recorder, matrices, meshes)
        {
        }
    };

    Composition::Composition(host::render::Renderer& recorder, std::uint32_t matrices) :
        resources(std::make_unique<Resources>(recorder)),
        renderer(recorder),
        capacity(matrices)
    {
    }

    Composition::~Composition() = default;

    bool Composition::Attach(Producer& producer, std::int32_t order, std::span<const Identifier> views)
    {
        const std::lock_guard lock(mutex);
        if (views.empty())
            views = std::span(&Viewmodel, 1);
        if (views.size() > Scene::MaxViews)
            return false;
        for (const auto& layer : layers)
            for (const auto& entry : layer->Entries)
                if (&entry->Source == &producer)
                    return false;
        std::size_t count = layers.size();
        for (std::size_t i = 0; i < views.size(); ++i)
        {
            if (!views[i].Value || std::ranges::contains(views.first(i), views[i]))
                return false;
            if (!std::ranges::contains(layers, views[i], &Layer::ID) && ++count > Scene::MaxViews)
                return false;
        }
        for (const auto id : views)
        {
            const auto found = std::ranges::find(layers, id, &Layer::ID);
            auto& layer = found == layers.end() ? *layers.emplace_back(std::make_unique<Layer>(id, renderer, capacity, resources->Meshes)) : **found;
            const auto position = std::ranges::upper_bound(layer.Entries, order, {}, &Layer::Entry::Order);
            layer.Entries.insert(position, std::make_unique<Layer::Entry>(producer, layer.Objects, order));
        }
        return true;
    }

    void Composition::Detach(Producer& producer)
    {
        const std::lock_guard lock(mutex);
        std::erase_if(layers, [&](auto& layer)
        {
            std::erase_if(layer->Entries, [&](const auto& entry)
            {
                return &entry->Source == &producer;
            });
            return layer->Entries.empty();
        });
    }

    bool Composition::HasOtherProducer(Identifier view, const Producer& source)
    {
        const std::lock_guard lock(mutex);
        const auto found = std::ranges::find(layers, view, &Layer::ID);
        return found != layers.end() && std::ranges::any_of((*found)->Entries, [&](const auto& entry)
        {
            return entry->Enabled && &entry->Source != &source;
        });
    }

    Result<void> Composition::Render(const View& view, bool history)
    {
        const std::lock_guard lock(mutex);
        const auto found = std::ranges::find(layers, view.ID, [](const auto& layer)
        {
            return layer->ID.Value;
        });
        if (found == layers.end())
            return std::unexpected(Error::InvalidView);
        auto& scene = (*found)->Objects;
        auto& entries = (*found)->Entries;
        const auto visit = [&](auto callback)
        {
            for (auto& entry : entries)
            {
                if (!entry->Enabled)
                    continue;
                try
                {
                    (entry->Source.*callback)(entry->Owner, view);
                }
                catch (...)
                {
                    entry->Enabled = false;
                    Logger::Error("graphics: producer disabled after callback exception");
                }
            }
        };
        visit(&Producer::Prepare);
        const auto* pass = renderer.GetCurrentPass();
        history = history || (pass && pass->Velocity);
        auto sealed = scene.Seal(std::span(&view, 1), history);
        if (!sealed && history && sealed.error() == Error::Unsupported)
            sealed = scene.Seal(std::span(&view, 1), false);
        if (!sealed)
            return sealed;
        visit(&Producer::Record);
        scene.EndFrame();
        return {};
    }
}
