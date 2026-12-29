#include <foundry/host/SoundControl.hpp>

#include <foundry/host/apu/Mixer.hpp>
#include <foundry/host/platform/AudioOutput.hpp>

#include <bkrnl/Kernel.hpp>

namespace foundry::host
{
    void SoundControl::SetSpeakerMode(SpeakerMode mode)
    {
        std::uint32_t channels = 2;
        if (mode == SpeakerMode::Surround)
        {
            channels = apu::SpeakerCount;
        }
        else if (mode == SpeakerMode::Automatic)
        {
            channels = output.GetDeviceChannels();
        }
        output.SetChannels(channels);
        const bool surround = output.GetChannels() >= apu::SpeakerCount;
        const bool mono = mode == SpeakerMode::Mono;
        {
            const auto lock = mixer.Lock();
            mixer.SetSurround(surround);
            mixer.SetMono(mono);
        }
        // Titles choose how they mix from it, most as they start, before the title runs.
        auto layout = mono ? bkrnl::SpeakerLayout::Mono : bkrnl::SpeakerLayout::Stereo;
        if (surround)
        {
            layout = bkrnl::SpeakerLayout::Surround;
        }
        kernel.SetSpeakers(layout);
    }
}
