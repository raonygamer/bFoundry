#pragma once

#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/screens/MissionBanner.hpp>

namespace foundry::ui::screens
{
    /// InGameOn's demo completion screen, separate from campaign results.
    class FOUNDRY_API MissionCompleteScene final : public PageScene
    {
    public:
        static constexpr std::string_view Movie = "MissionComplete"; ///< Front end movie key.

        /// Builds the non-interactive page. The game owns the next transition.
        ///
        /// @param movie Registered movie name.
        /// @return A page showing the demo completion banner.
        static std::unique_ptr<PageScene> Make(GPointer<const char> movie);

        /// Creates the full-screen backdrop and status announcement.
        MissionCompleteScene();

    private:
        /// Runs the authored twenty-frame entrance once.
        ///
        /// @param time Scene clock.
        /// @param input Unclaimed input.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

        MissionBanner banner; ///< Demo message and logo.
        float frame = 0.f;    ///< Current frame of the announcement.
    };
}
