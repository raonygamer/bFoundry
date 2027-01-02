#pragma once

#include <foundry/graphics/SceneTypes.hpp>

#include <foundry/Identifier.hpp>
#include <foundry/graphics/Scene.hpp>

#include <memory>
#include <mutex>
#include <vector>

namespace foundry::graphics
{
    class FilterStack;

    /// One title or mod participant in scene production. Borrowed only during its registered lifetime.
    /// @note Both callbacks run synchronously under the recording lock. Never reenter Direct3D, call
    ///       title code, change registrations or retain the provider or view references.
    class FOUNDRY_API Producer
    {
    public:
        /// Release resources after withdrawal from the scene.
        virtual ~Producer() = default;
        /// Edit persistent instances before the scene is sealed. Only changed poses need an update.
        /// @param owner Scope assigned to this producer.
        /// @param view Camera for this pass.
        virtual void Prepare(Provider& owner, const View& view) = 0;
        /// Submit ordered batches after every producer has finished editing.
        /// @param owner Scope assigned to this producer.
        /// @param view Camera for this pass, slot zero in Provider::Draw.
        virtual void Record(Provider& owner, const View& view) = 0;
    };

    /// Ordered scenes with an independent provider for each producer and view pair.
    class FOUNDRY_API Composition
    {
    public:
        /// @param recorder Recorder used by all producers.
        /// @param matrices Matrix capacity of each independently submitted view.
        Composition(host::render::Renderer& recorder, std::uint32_t matrices);
        /// Drop remaining registrations without calling the owners.
        ~Composition();

        /// @return Ordered colour processing shared by all producers.
        FilterStack& GetFilters() noexcept;

        /// @return Shared mesh templates for device initialization before attaching producers.
        MeshPrograms& GetMeshPrograms() noexcept;

        /// Publish a producer after successful startup. Equal priorities retain registration order.
        /// @param producer Borrowed until Detach returns.
        /// @param order Lower values draw first. The title uses zero.
        /// @param views Distinct view IDs to receive. An empty span selects the first-person view.
        /// @return False for duplicate registrations, invalid IDs or more than Scene::MaxViews views.
        bool Attach(Producer& producer, std::int32_t order = 0, std::span<const Identifier> views = {});
        /// Withdraw a producer and drain running callbacks before releasing its instance storage.
        /// @param producer Registration to remove before stopping the module.
        void Detach(Producer& producer);
        /// Check demand before allocating optional targets. Call outside producer callbacks.
        /// @param view Optional view.
        /// @param source Producer with no work of its own for this picture.
        /// @return Whether another enabled producer subscribes to this view.
        bool HasOtherProducer(Identifier view, const Producer& source);

        /// Record a single-view scene in the active pass, with no callbacks retained for playback.
        /// @param view Active camera.
        /// @param history Retain prior poses even in passes without a velocity attachment.
        /// @return Failure when the scene cannot be sealed. Throwing producers are disabled until detached.
        Result<void> Render(const View& view, bool history = false);

    private:
        struct Layer;
        struct Resources;
        std::unique_ptr<Resources> resources;       ///< Shared schedule registry and mesh templates.
        host::render::Renderer& renderer;           ///< Shared device, borrowed for all scenes.
        std::uint32_t capacity;                     ///< Matrices per scene.
        std::mutex mutex;                           ///< Serializes registration and withdrawal with an entire recording.
        std::vector<std::unique_ptr<Layer>> layers; ///< Independent view histories in submission order.
    };
}
