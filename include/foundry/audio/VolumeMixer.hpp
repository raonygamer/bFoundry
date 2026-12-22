#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <cstdint>
#include <memory>

namespace bjit::guest
{
    class Machine;
}

namespace black
{
    struct SoundMix;
}

namespace foundry
{
    class HookGroup;
    class Settings;
}

namespace foundry::ui::options
{
    struct OptionPage;
}

/// Player adjustments to BLACK's own sound mix.
namespace foundry::audio
{
    /// Holds the volume controls shared by the options page and the mission mixer.
    class FOUNDRY_API VolumeMixer
    {
    public:
        /// Starts every group at its original level.
        VolumeMixer() noexcept;

        /// Checks the title's mix update and registers the controls and hooks together.
        ///
        /// @param hooks Owner of the hooks for the life of the runtime.
        /// @param machine Loaded title to verify.
        /// @param settings Persistent runtime preferences.
        /// @param page Mixer options shared by the front end and pause menu.
        /// @return False without adding rows or hooks if the update differs.
        static bool Install(HookGroup& hooks, bjit::guest::Machine& machine, Settings& settings, ui::options::OptionPage& page);

        /// Loads the channel levels and binds the rows to the same state.
        ///
        /// @param settings Preferences that outlive the options.
        /// @param page Destination for the sliders.
        /// @return Mixer retained by the rows.
        static std::shared_ptr<VolumeMixer> Create(Settings& settings, ui::options::OptionPage& page);

        /// Requests a fresh set of native targets after a slider changes.
        ///
        /// @param mix Current mission's mix before BLACK compares its masks.
        void Refresh(black::SoundMix& mix) noexcept;

        /// Applies the user's balance once to a newly built set of targets.
        ///
        /// @param mix Freshly combined preset gains, before interpolation.
        void Apply(black::SoundMix& mix) const noexcept;

    private:
        std::array<std::int32_t, 18> levels = {}; ///< Percentages in native group order.
        bool changed = false;                     ///< A slider change awaiting the title's next mix update.
    };
}
