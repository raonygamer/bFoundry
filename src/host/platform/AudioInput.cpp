#include <foundry/host/platform/AudioInput.hpp>
#include <foundry/host/platform/AudioOutput.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>

namespace foundry::host::platform
{
    std::unique_ptr<AudioInput> AudioInput::Open(const AudioOutput& host, AudioSink& sink)
    {
        if (!host.IsAudible())
        {
            return {};
        }

        const SDL_AudioSpec spec = { SDL_AUDIO_F32, 1, static_cast<int>(Rate) };
        std::unique_ptr<AudioInput> input(new AudioInput());
        input->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, &spec, [](void* user, SDL_AudioStream* source, int, int available)
        {
            std::array<float, Rate / 100> samples;
            while (available > 0)
            {
                const int read = SDL_GetAudioStreamData(source, samples.data(), std::min(available, static_cast<int>(sizeof(samples))));
                if (read <= 0)
                {
                    break;
                }
                static_cast<AudioSink*>(user)->Record(std::span(samples).first(static_cast<std::size_t>(read) / sizeof(float)));
                available -= read;
            }
        }, &sink);

        if (!input->stream || !SDL_ResumeAudioStreamDevice(input->stream))
        {
            return {};
        }
        return input;
    }

    AudioInput::~AudioInput()
    {
        if (stream)
        {
            SDL_DestroyAudioStream(stream);
        }
    }
}
