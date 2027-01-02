#pragma once

#include <foundry/graphics/Composition.hpp>
#include <runner/package/Path.hpp>

#include <cstdint>
#include <functional>

namespace foundry::host
{
    struct Context;
}

namespace foundry::display
{
    class MaterialImages;
    enum class GlowStyle : std::uint8_t;

    /// Coordinate BLACK's display hooks and submit procedural views through the shared scene.
    class FOUNDRY_API SceneRenderer final : public graphics::Producer
    {
    public:
        /// @param session Active title and rendering services.
        /// @param composition Shared scene used by the title and mods.
        /// @param shaders Package directory containing offline compiled programs.
        SceneRenderer(host::Context& session, graphics::Composition& composition, const runner::package::Path& shaders);
        /// Remove the scene hooks and withdraw the producer before releasing its resources.
        ~SceneRenderer() override;

        /// @param visible Optional visibility policy evaluated before recording the first-person view.
        /// Install before starting the title. An empty policy shows the equipped item.
        void SetViewmodelVisibility(std::function<bool()> visible);

        /// Set the glow filter on the recording thread between pictures.
        /// @param style Emission sampling style, initially GlowStyle::Original.
        void SetGlowStyle(GlowStyle style) noexcept;

        /// @return Texture working set shared by scene and interface recording for this session.
        MaterialImages& GetImages() noexcept;

        /// Procedural views have no persistent mesh instances to update.
        /// @param owner Producer instance storage.
        /// @param view Active camera.
        void Prepare(graphics::Provider& owner, const graphics::View& view) override;
        /// Record the active procedural effect.
        /// @param owner Producer instance storage.
        /// @param view Active camera.
        void Record(graphics::Provider& owner, const graphics::View& view) override;

    private:
        struct State;
        std::unique_ptr<State> state; ///< Title hooks, mesh producer and active effects.
    };
}
