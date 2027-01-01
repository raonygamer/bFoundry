#pragma once

#include <foundry/Identifier.hpp>
#include <foundry/graphics/Scene.hpp>

#include <memory>
#include <mutex>
#include <vector>

namespace foundry::graphics
{
    /// Stable identity of the first-person view shared with rendering extensions.
    inline constexpr Identifier Viewmodel = Identifier("foundry:viewmodel");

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

    /// A shared ordered scene with one isolated provider per active producer.
    class FOUNDRY_API Composition
    {
    public:
        /// @param recorder Recorder used by all producers.
        /// @param matrices Matrix capacity of the shared scene.
        Composition(host::render::Renderer& recorder, std::uint32_t matrices);
        /// Drop remaining registrations without calling the owners.
        ~Composition();

        /// Publish a producer after successful startup. Equal priorities retain registration order.
        /// @param producer Borrowed until Detach returns.
        /// @param order Lower values draw first. The title uses zero.
        /// @return False when this producer is already registered.
        bool Attach(Producer& producer, std::int32_t order = 0);
        /// Withdraw a producer and drain running callbacks before releasing its instance storage.
        /// @param producer Registration to remove before stopping the module.
        void Detach(Producer& producer);
        /// Record a single-view scene in the active pass, with no callbacks retained for playback.
        /// @param view Active camera.
        /// @param history Whether to retain prior poses.
        /// @return Failure when the scene cannot be sealed. Throwing producers are disabled until detached.
        Result<void> Render(const View& view, bool history);

    private:
        /// Stable storage for a producer and its owned scene handles.
        struct Entry;
        Scene scene;                                 ///< Poses shared across every registration.
        std::mutex mutex;                            ///< Serializes registration and withdrawal with an entire recording.
        std::vector<std::unique_ptr<Entry>> entries; ///< Ordered once at registration.
    };
}
