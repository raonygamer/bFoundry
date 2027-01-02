#pragma once

#include <foundry/graphics/Composition.hpp>
#include <runner/package/Path.hpp>

namespace foundry::host
{
    struct Context;
}

namespace foundry::display
{
    class MaterialImages;

    /// Submit BLACK's world, characters, effects and equipped item through the shared scene.
    class FOUNDRY_API SceneRenderer final : public graphics::Producer
    {
    public:
        /// @param session Active title and rendering services.
        /// @param composition Shared scene used by the title and mods.
        /// @param shaders Package directory containing offline compiled programs.
        SceneRenderer(host::Context& session, graphics::Composition& composition, const runner::package::Path& shaders);
        /// Remove the scene hooks and withdraw the producer before releasing its resources.
        ~SceneRenderer() override;

        /// @return Texture working set shared by scene and interface recording for this session.
        MaterialImages& GetImages() noexcept;

        /// Resolve resident materials, transforms and joint palettes.
        /// @param owner Producer instance storage.
        /// @param view Active camera.
        void Prepare(graphics::Provider& owner, const graphics::View& view) override;
        /// Submit the prepared strips in display order.
        /// @param owner Producer instance storage.
        /// @param view Active camera.
        void Record(graphics::Provider& owner, const graphics::View& view) override;

    private:
        struct State;
        std::unique_ptr<State> state; ///< Title list hook, active pose and resident geometry.
    };
}
