#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

namespace foundry::input
{
    class Controls;
}

namespace foundry::debug
{
    class MissionTools;

    /// Reproducible starting point for a test.
    struct Scenario
    {
        std::uint8_t Level = 0;                   ///< Title level ID or a registered level.
        int Unit = 1;                             ///< One-based stage.
        std::optional<std::uint32_t> Difficulty;  ///< From easy (0) through Black Ops (3), otherwise unchanged.
        std::optional<std::array<float, 3>> Feet; ///< Player position, otherwise the stage spawn.
        float Heading = 0.f;                      ///< Horizontal view angle in radians, used with Feet.
        std::optional<float> Pitch;               ///< View angle above the horizon in radians.
        bool HideHUD = false;                     ///< Whether the player's HUD stays hidden.
        bool HideViewmodel = false;               ///< Whether the item in the player's hands stays hidden.
        bool RemoveEnemies = false;               ///< Whether enemies leave the level and the mission creates none.
        bool FreezeEnemies = false;               ///< Whether the AI stops updating.
        bool IgnorePlayer = false;                ///< Whether enemies disregard the player.
        bool Invulnerable = false;                ///< Whether the player takes no damage.
        bool EndlessAmmo = false;                 ///< Whether the held weapon keeps its rounds.
        bool Restart = false;                     ///< Whether to reload a stage that is already active.
    };

    /// Takes the game from any menu or mission to a requested scenario, one step a frame.
    ///
    /// @note Use on the title thread. It assigns the player and enters the mission directly. The profile check
    ///       still runs, since it loads the picture and sound settings.
    class FOUNDRY_API ScenarioDirector
    {
    public:
        /// Progress of the latest request.
        enum class Step : std::uint8_t
        {
            Idle,     ///< Nothing requested.
            FrontEnd, ///< Passing the title screen.
            Loading,  ///< Waiting for the requested stage.
            Placing,  ///< Moving the player and turning the view.
            Ready,    ///< The scenario holds.
            Failed    ///< See GetError.
        };

        /// @param missionTools Commands used to reach the scenario. It owns this director.
        /// @param inputControls Optional ports and camera, needed for the HUD and the pitch.
        ScenarioDirector(MissionTools& missionTools, input::Controls* inputControls) noexcept;

        /// Replaces the current request.
        ///
        /// @param request Destination and overrides. The overrides persist after arrival.
        /// @return False if a needed input service is missing.
        bool Begin(const Scenario& request);
        /// Advances the request.
        void Frame();

        /// @return Progress at the last frame.
        Step GetStep() const noexcept
        {
            return step;
        }

        /// @return Static reason for a failure, otherwise empty.
        std::string_view GetError() const noexcept
        {
            return error;
        }

    private:
        using Clock = std::chrono::steady_clock; ///< Bounds a request the game never completes.

        /// Assigns the player, waits for the profile and enters the mission.
        void PassFrontEnd();
        /// Travels where the mission started at another stage.
        void AwaitStage();
        /// Places the player until the view matches.
        void Place();
        /// Ends the request and restores the menus' pace.
        ///
        /// @param outcome Ready or Failed.
        /// @param reason Static text for a failure.
        void Finish(Step outcome, std::string_view reason = {});
        /// Removes or restores menu animations.
        ///
        /// @param fast Whether the front end runs without them.
        void Hurry(bool fast) noexcept;

        MissionTools& tools;              ///< Owner of the commands.
        input::Controls* controls;        ///< Borrowed input or null.
        Scenario scenario;                ///< Current request.
        Step step = Step::Idle;           ///< Current progress.
        std::string_view error;           ///< Static failure text.
        Clock::time_point deadline;       ///< Limit for the whole request.
        Clock::time_point placed;         ///< When the placement step began.
        std::uint32_t frames = 0;         ///< Frames spent in the current step.
        std::array<float, 3> facing = {}; ///< View direction at the previous frame while placing.
        bool travelled = false;           ///< Whether a stage change was already requested.
        bool hurried = false;             ///< Whether this request removed the animations.
        bool animated = true;             ///< Animation setting to restore.
    };
}
