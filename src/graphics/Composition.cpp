#include <foundry/graphics/Composition.hpp>

#include <foundry/Logger.hpp>

#include <algorithm>

namespace foundry::graphics
{
    /// Registration state lives in the runtime and holds no module-owned deleters.
    struct Composition::Entry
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

    Composition::Composition(host::render::Renderer& recorder, std::uint32_t matrices) :
        scene(recorder, matrices)
    {
    }

    Composition::~Composition() = default;

    bool Composition::Attach(Producer& producer, std::int32_t order)
    {
        const std::lock_guard lock(mutex);
        if (std::ranges::any_of(entries, [&](const auto& entry)
        {
            return &entry->Source == &producer;
        }))
            return false;
        const auto position = std::ranges::upper_bound(entries, order, {}, &Entry::Order);
        entries.insert(position, std::make_unique<Entry>(producer, scene, order));
        return true;
    }

    void Composition::Detach(Producer& producer)
    {
        const std::lock_guard lock(mutex);
        std::erase_if(entries, [&](const auto& entry)
        {
            return &entry->Source == &producer;
        });
    }

    Result<void> Composition::Render(const View& view, bool history)
    {
        const std::lock_guard lock(mutex);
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
