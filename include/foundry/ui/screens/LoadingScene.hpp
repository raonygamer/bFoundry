#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/MovieStage.hpp>

#include <foundry/ui/PageScene.hpp>

#include <bjit/guest/Memory.hpp>

#include <memory>
#include <string_view>

namespace foundry::ui::screens
{
    /// Replaces loading_screen with the movie's looping glints and moving sprites across the full display. UI
    /// SCALE controls the LOADING text, underline and running squares independently.
    class FOUNDRY_API LoadingScene final : public PageScene
    {
    public:
        /// The front end's name for the movie, in Loading.bin.
        static constexpr std::string_view Movie = "loading_screen";

        /// Creates a UI-scaled canvas that keeps the loading text inside the display.
        /// @param tree Loading or briefing scene.
        /// @return Parent of the text and progress line.
        static scene::NodeID AddContent(scene::NodeTree& tree);

        /// Adds the shared anchor for the progress line and briefing hint.
        /// @param tree Destination layout.
        /// @param parent Scaled loading canvas.
        /// @return Progress strip on the stage.
        static scene::NodeID AddBar(scene::NodeTree& tree, scene::NodeID parent);

        /// Looks up the first texture page before replacing the loading movie.
        ///
        /// @param movie Movie name as loaded in title memory.
        /// @return New scene or null to keep the original movie when the texture is missing.
        static std::unique_ptr<PageScene> Make(GPointer<const char> movie);

        /// Constructs a full-size animated background and a separately scaled loading indicator.
        ///
        /// @param texture Guest address of the borrowed Direct3D texture header containing the body and glint.
        explicit LoadingScene(bjit::guest::Address texture);

        /// Refreshes the localized label and retries font binding until the game font is available.
        ///
        /// @param time Frame timing from the scene stack.
        /// @param input Unused stack input. The front end owns page input.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        /// Tries to install the game's first font on LOADING.
        ///
        /// @return False until the font and label component are both available.
        bool SetFont();

        scene::NodeID label;      ///< Text node above the progress line.
        GameStringText labelText; ///< Live localization binding for LOADING.
        bool hasFont = false;     ///< Whether the label acquired its game font.
    };
}
