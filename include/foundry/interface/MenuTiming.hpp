#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/FrontEnd.hpp>

#include <foundry/GFunction.hpp>

#include <cstdint>

namespace foundry::interface
{
    /// How fast the menus' movies play, as the interface's settings ask: the title screen's opening sped up,
    /// every animation at a multiple of its speed, or none at all, each page's opening and closing run through at
    /// once with their actions and sounds. On the title's thread, from the front end's update, before Apt
    /// advances.
    class FOUNDRY_API MenuTiming
    {
    public:
        static constexpr std::int32_t LeastSpeed = 1; ///< Normal playback multiplier.
        static constexpr std::int32_t MostSpeed = 5;  ///< Largest selectable playback multiplier.
        /// The title screen's opening plays at up to this many times more.
        static constexpr std::uint32_t TitleBoost = 5;
        /// The most frames run through at once with animations off.
        static constexpr std::uint32_t MostSteps = 150;

        /// Selects ordinary playback or fast-forwarding through transitions.
        ///
        /// @param playing True to show page transitions at the configured speed.
        static void SetAnimations(bool playing) noexcept;
        /// Checks the shared playback setting.
        ///
        /// @return True when transitions should animate normally.
        static bool HasAnimations() noexcept;
        /// Stores a playback multiplier for animated pages.
        ///
        /// @param speed Requested multiple, clamped to LeastSpeed through MostSpeed.
        static void SetSpeed(std::int32_t speed) noexcept;
        /// Reads the shared playback multiplier.
        ///
        /// @return The clamped speed before any title screen acceleration.
        static std::int32_t GetSpeed() noexcept;
        /// Reads the multiplier for the black fades between scenes.
        ///
        /// @note With animations off the fades still hide the change of scene, as short as the settings allow.
        /// @return The selected speed, MostSpeed with animations off.
        static std::int32_t GetFadeSpeed() noexcept;

        /// Scales the pending tick or advances through a disabled transition while retaining its actions and
        /// sounds.
        ///
        /// @note Call on the title thread just before the game's AptAdvance. Fast-forwarding runs at most
        ///       MostSteps frames.
        /// @param frontEnd Current front end, observed across movie advances.
        /// @param elapsed Milliseconds supplied by the game.
        /// @param aptAdvance Apt step function for advancing individual frames.
        /// @return Milliseconds still to advance, zero after fast-forwarding and unchanged if the page or
        ///         required timing is unavailable.
        std::uint32_t Advance(const black::FrontEnd& frontEnd, std::uint32_t elapsed, const GFunction<void(std::uint32_t)>& aptAdvance);

    private:
        /// Checks playback in the current page's opening clips.
        ///
        /// @return True if Main or its TextAnim child is playing.
        static bool OpeningPlays();
        /// Checks whether a page transition can stop advancing.
        ///
        /// @return True for a missing timeline or a Main clip at its final frame.
        static bool IsPlayedOut();

        bool openingDone = false; ///< Prevents subsequent playback on an already opened page from being skipped.
    };
}
