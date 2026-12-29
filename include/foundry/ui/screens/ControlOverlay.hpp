#pragma once

#include <foundry/Export.hpp>
#include <foundry/input/controls/GamepadLayout.hpp>
#include <foundry/ui/scene/Scene.hpp>

#include <foundry/host/Input.hpp>

#include <array>
#include <optional>

namespace foundry::input
{
    class Controls;
}

namespace foundry::interface
{
    class PromptAtlas;
}

namespace foundry::i18n
{
    class Captions;
}

namespace foundry::ui::screens
{
    /// A passive HUD legend with retained bindings and live trigger feedback.
    class FOUNDRY_API ControlOverlay final : public scene::Scene
    {
    public:
        /// @param input Source of current mappings and trigger effects.
        /// @param images Artwork shared with inline game prompts.
        /// @param translations Label translator or null for English.
        ControlOverlay(input::Controls& input, const interface::PromptAtlas& images, const i18n::Captions* translations);

    private:
        /// Inputs to the cached set of action rows.
        struct Bindings
        {
            bool Keyboard;                          ///< Select keyboard bindings instead of pad artwork.
            std::uint64_t Revision;                 ///< Keyboard mapping generation.
            std::uint64_t Language;                 ///< Translation generation.
            foundry::host::ControllerFamily Family; ///< Artwork family of the selected controller.
            input::GamepadLayout Layout;            ///< Current physical button permutation.
            const scene::TextMeasure* Metrics;      ///< Available after the game font loads.
        };

        /// @copydoc scene::Scene::Update
        void Update(const scene::FrameTime&, scene::SceneInput&) override;
        /// Renders only the live input over the cached trigger rails.
        /// @param painter Scene recorder, reset to the canvas after drawing.
        void Draw(scene::Painter& painter, const scene::FrameTime&) override;
        /// Replaces the retained panel when the player changes devices or remaps an action.
        /// @param bindings Snapshot shared by every prompt on the new panel.
        void Build(const Bindings& bindings);

        input::Controls& controls;                ///< Borrowed for the life of the runtime.
        const interface::PromptAtlas& atlas;      ///< Runtime icon atlas.
        const i18n::Captions* captions;           ///< Optional action translator.
        std::optional<Bindings> previous;         ///< Last layout recorded into the scene.
        scene::NodeID panel;                      ///< Common parent of the static rows.
        std::array<scene::NodeID, 2> tracks = {}; ///< Gauge anchors for the physical triggers.
    };
}
