#pragma once

#include <foundry/Export.hpp>

#include <foundry/host/Sound.hpp>

namespace bkrnl
{
    class Kernel;
}

namespace foundry::host
{
    namespace apu
    {
        class Mixer;
    }

    namespace platform
    {
        class AudioOutput;
    }

    /// bFoundry's Sound: the speakers the mixer mixes for and the output plays, which the console's audio setting
    /// reports to the title.
    class FOUNDRY_API SoundControl final : public Sound
    {
    public:
        /// Connects speaker changes to playback and the console audio configuration.
        ///
        /// @note All three services must outlive this object.
        /// @param audioMixer Mixer performing spatial panning.
        /// @param audioOutput Host output responsible for channel routing.
        /// @param guestKernel Kernel exposing the speaker setting to the title.
        SoundControl(apu::Mixer& audioMixer, platform::AudioOutput& audioOutput, bkrnl::Kernel& guestKernel) noexcept :
            mixer(audioMixer),
            output(audioOutput),
            kernel(guestKernel)
        {
        }

        /// @copydoc Sound::SetSpeakerMode
        void SetSpeakerMode(SpeakerMode mode) override;

    private:
        apu::Mixer& mixer;             ///< Mixes the title's voices for the requested layout.
        platform::AudioOutput& output; ///< Sends the resulting channels to the host device.
        bkrnl::Kernel& kernel;         ///< Reports the emulated audio configuration to the title.
    };
}
