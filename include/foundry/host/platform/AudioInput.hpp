#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <memory>
#include <span>

struct SDL_AudioStream;

namespace foundry::host::platform
{
    class AudioOutput;

    /// Receives mono samples from a recording device.
    class AudioSink
    {
    public:
        /// @param samples Borrowed floating-point frames at AudioInput::Rate.
        /// @note Runs on the device thread. Do not block, allocate or retain the span.
        virtual void Record(std::span<const float> samples) noexcept = 0;

    protected:
        /// The caller owns the sink.
        ~AudioSink() = default;
    };

    /// A live recording on the host's existing audio subsystem. Keeps no recording history.
    class FOUNDRY_API AudioInput final
    {
    public:
        static constexpr std::uint32_t Rate = 48000; ///< Mono frames recorded each second.

        /// Opens the default microphone. The platform may request recording permission.
        /// @param host The host output whose audio subsystem remains alive throughout recording.
        /// @param sink Consumer that outlives the recording.
        /// @return Null for silent hosts, denied permission or device failure.
        /// @note Open on explicit user input, off the render and simulation threads.
        static std::unique_ptr<AudioInput> Open(const AudioOutput& host, AudioSink& sink);

        /// Stops recording and waits for the last callback.
        ~AudioInput();
        /// Only one owner closes the recording.
        AudioInput(const AudioInput&) = delete;
        /// An active stream cannot be replaced.
        AudioInput& operator=(const AudioInput&) = delete;

    private:
        /// An unopened recording.
        AudioInput() = default;

        SDL_AudioStream* stream = nullptr; ///< Owned recording stream and logical device.
    };
}
