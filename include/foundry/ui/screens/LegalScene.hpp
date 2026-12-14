#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

namespace foundry::ui::screens
{
    /// Notification at the end of the timed legal notice.
    struct LegalNoticeFinished final : events::EventOf<LegalNoticeFinished>
    {
        static constexpr std::string_view Name = "foundry.legal.finished"; ///< Event bus key.

        std::string Next = "BootSequence"; ///< Next page after the notice.
    };

    /// The game's localized legal notice before the logo sequence.
    class FOUNDRY_API LegalScene final : public PageScene
    {
    public:
        static constexpr std::string_view Movie = "LegalScreen"; ///< FEMain movie name.

        /// Creates the timed legal notice.
        /// @param movie Name supplied by the page registry.
        /// @return New scene.
        static std::unique_ptr<PageScene> Make(GPointer<const char> movie);

        /// Updates the text and counts presentation time while visible.
        /// @param time Elapsed time this frame.
        /// @param input Unclaimed scene input.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

        /// Hands the front end to the logo sequence on the final key.
        /// @param frontEnd Active game front end.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;

    private:
        /// Places the legal field on the game's centered stage.
        LegalScene();

        scene::NodeID text;     ///< Full legal text field.
        GameStringText binding; ///< Active language binding.
        bool hasFont = false;   ///< The game font has become available.
        float elapsed = 0.f;    ///< Presentation time in seconds.
        bool routed = false;    ///< Final key already processed.
    };
}
