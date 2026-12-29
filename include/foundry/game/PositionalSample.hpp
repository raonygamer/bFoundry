#pragma once

#include <foundry/Export.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/black/WaveBank.hpp>

namespace black
{
    struct SoundSample;
}

namespace foundry::game
{
    /// Register a named mono sample with the title's positional sound driver.
    ///
    /// @param source Validated PCM or Xbox ADPCM wave from the mounted game.
    /// @return A persistent sample for PlayRequest, or null when unavailable.
    /// @note Call on the title thread once per resource. DirectSound keeps the
    ///       sample memory until shutdown, including while voices are still active.
    FOUNDRY_API GPointer<black::SoundSample> CreatePositionalSample(const black::WaveBank::Entry& source);
}
