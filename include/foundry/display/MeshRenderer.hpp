#pragma once

#include <foundry/display/CasingBatch.hpp>
#include <foundry/graphics/Composition.hpp>
#include <foundry/host/render/FrameSurface.hpp>

namespace foundry::display
{
    class MaterialImages;
    class MeshCache;
    class ScenePrograms;

    /// Title producer for rigid lists, skinned meshes, light volumes and casings.
    /// @note Borrowed scene services must outlive the producer.
    class FOUNDRY_API MeshRenderer final : public graphics::Producer
    {
    public:
        /// @param recorder Active device.
        /// @param composition Shared scene registrations.
        /// @param images Material texture cache.
        /// @param meshes Shared resident geometry.
        /// @param programs Offline shader templates.
        /// @param fog Current atmosphere, read when submitting a view.
        MeshRenderer(host::render::Renderer& recorder, graphics::Composition& composition, MaterialImages& images, MeshCache& meshes, ScenePrograms& programs, const graphics::LinearFog& fog);
        /// Withdraw all mesh views before releasing their histories.
        ~MeshRenderer() override;

        /// @param image Reflection texture selected at level initialization.
        void SetReflectionMap(GPointer<const black::DrawTexture> image);
        /// Record a scheduled display list in the already selected target.
        /// @param frame Admitted picture index.
        /// @param size Active extent, including reduced cameras.
        /// @param display Camera and display lists.
        /// @param view Scheduled mesh view.
        /// @param illuminated Apply the first-person flash lighting.
        void RenderView(std::uint64_t frame, host::render::Extent size, const black::Display& display, Identifier view, bool illuminated = false);
        /// @param surface Admitted picture.
        /// @param display Current title camera.
        /// @param list Title list with its view index.
        void RenderList(host::render::FrameSurface& surface, const black::Display& display, const black::DrawList& list);
        /// @param surface Admitted picture.
        /// @param display Current title camera.
        /// @param pool Active and stationary cartridge cases.
        /// @param lighting Local lighting for moving cases.
        void RenderCasings(host::render::FrameSurface& surface, const black::Display& display, const black::CasingList& pool, GPointer<const black::DrawLighting> lighting);
        /// @param frame Admitted picture index.
        /// @param size Reflection extent.
        /// @param display Reflected camera and its two additive lists.
        void RenderSecondary(std::uint64_t frame, host::render::Extent size, const black::Display& display);
        /// @param frame Admitted picture index.
        /// @param size Emission raster extent.
        /// @param display Main camera and light volumes.
        /// @return Whether a gap in the emission history requires a fresh resolve.
        bool RenderVolumes(std::uint64_t frame, host::render::Extent size, const black::Display& display);

        /// @param owner Provider for the current camera.
        /// @param view View about to seal.
        void Prepare(graphics::Provider& owner, const graphics::View& view) override;
        /// @param owner Provider holding the prepared instances.
        /// @param view Sealed camera for the ordered mesh batches.
        void Record(graphics::Provider& owner, const graphics::View& view) override;

    private:
        struct State;
        std::unique_ptr<State> state; ///< Persistent layers and per-list scratch.
    };
}
