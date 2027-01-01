#pragma once

#include <foundry/graphics/Composition.hpp>
#include <runner/package/Path.hpp>

namespace foundry::host
{
    struct Context;
}

namespace foundry::display
{
    /// Render the equipped item from BLACK's animated display list.
    class FOUNDRY_API ViewmodelRenderer final : public graphics::Producer
    {
    public:
        /// @param session Active title and rendering services.
        /// @param composition Shared scene used by the title and mods.
        /// @param shaders Package directory containing offline compiled programs.
        ViewmodelRenderer(host::Context& session, graphics::Composition& composition, const runner::package::Path& shaders);
        /// Remove the list hook and withdraw the producer before releasing its resources.
        ~ViewmodelRenderer() override;

        /// Build the skin palettes for visible entries.
        /// @param owner Producer instance storage.
        /// @param view Active first-person camera.
        void Prepare(graphics::Provider& owner, const graphics::View& view) override;
        /// Submit the prepared strips in display order.
        /// @param owner Producer instance storage.
        /// @param view Active first-person camera.
        void Record(graphics::Provider& owner, const graphics::View& view) override;

    private:
        struct State;
        std::unique_ptr<State> state; ///< Title list hook, active pose and resident geometry.
    };
}
