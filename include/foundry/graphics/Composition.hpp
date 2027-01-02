#pragma once

#include <foundry/Identifier.hpp>
#include <foundry/graphics/Scene.hpp>

#include <memory>
#include <mutex>
#include <vector>

namespace foundry::graphics
{
    class FilterStack;

    /// Camera-centred sky before depth-tested world geometry.
    inline constexpr Identifier Sky = Identifier("foundry:sky");

    /// Sky of the reflected camera, before its additive geometry and particles.
    inline constexpr Identifier ReflectedSky = Identifier("foundry:reflected_sky");

    /// Water surfaces in the main scene, after the reflected camera is complete.
    inline constexpr Identifier Water = Identifier("foundry:water");

    /// Opaque world geometry in the active scene camera.
    inline constexpr Identifier World = Identifier("foundry:world");

    /// Animated character meshes in the scene camera, after the primary world list.
    inline constexpr Identifier Characters = Identifier("foundry:characters");

    /// Depth-ordered surfaces after the character list.
    inline constexpr Identifier Translucent = Identifier("foundry:translucent");

    /// Wind-animated ground cover. Each visible unit submits its patch batch in the scene camera.
    inline constexpr Identifier GroundCover = Identifier("foundry:ground_cover");

    /// Projected contact shadows before ground cover.
    inline constexpr Identifier ContactShadows = Identifier("foundry:contact_shadows");

    /// Impact marks on world geometry, rigid props and individual components.
    inline constexpr Identifier Decals = Identifier("foundry:decals");

    /// Screen-space filters after the scene and before the interface.
    inline constexpr Identifier ScreenTint = Identifier("foundry:screen_tint");

    /// World particles in the scene camera.
    inline constexpr Identifier Particles = Identifier("foundry:particles");

    /// Emissions sharing colour and read-only depth with light volumes at the active glow resolution.
    inline constexpr Identifier ParticleGlow = Identifier("foundry:particle_glow");

    /// Eighth-resolution emissions spread over a wider area.
    inline constexpr Identifier ParticleHalo = Identifier("foundry:particle_halo");

    /// Particles submitted by the secondary scene camera.
    inline constexpr Identifier SecondaryParticles = Identifier("foundry:secondary_particles");

    /// Additive light volumes before the particle pass.
    inline constexpr Identifier LightVolumes = Identifier("foundry:light_volumes");

    /// Secondary camera light volumes, independent of main-camera glow.
    inline constexpr Identifier SecondaryLightVolumes = Identifier("foundry:secondary_light_volumes");

    /// Second additive mesh list before particles in the secondary camera.
    inline constexpr Identifier SecondaryEmissions = Identifier("foundry:secondary_emissions");

    /// Intact window panes and simulated glass shards before sparks.
    inline constexpr Identifier Glass = Identifier("foundry:glass");

    /// Additive spark trails in the scene camera.
    inline constexpr Identifier Sparks = Identifier("foundry:sparks");

    /// Additive projectile streaks and laser sights.
    inline constexpr Identifier Tracers = Identifier("foundry:tracers");

    /// Ejected and stationary cartridge cases before the late world list.
    inline constexpr Identifier Casings = Identifier("foundry:casings");

    /// Unsorted world geometry after cartridges and before scene effects.
    inline constexpr Identifier LateWorld = Identifier("foundry:late_world");

    /// First-person flashes in the world camera, after camera blur.
    inline constexpr Identifier MuzzleFlash = Identifier("foundry:muzzle_flash");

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
