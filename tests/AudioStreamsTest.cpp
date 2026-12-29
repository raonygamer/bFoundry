#include <foundry/host/platform/AudioInput.hpp>
#include <foundry/host/platform/AudioOutput.hpp>
#include <runner/tests/Suite.hpp>

#include <algorithm>
#include <atomic>

namespace
{
    /// Counts unexpected callbacks without ever recording sound.
    struct Probe final : foundry::host::platform::AudioSource, foundry::host::platform::AudioSink
    {
        /// @param frames Samples to silence.
        /// @param channels Number of output channels.
        void Render(std::span<float> frames, [[maybe_unused]] std::uint32_t channels) override
        {
            std::ranges::fill(frames, 0.f);
            Called = true;
        }

        /// @param samples Unused recording data.
        void Record([[maybe_unused]] std::span<const float> samples) noexcept override
        {
            Called = true;
        }

        std::atomic<bool> Called = false; ///< Whether either callback ran.
    };
}

/// Checks that additional audio streams cannot open devices on a silent server.
/// @return Zero if the server stays silent.
static int Run()
{
    using namespace foundry::host::platform;
    Probe original;
    Probe extra;
    const auto host = AudioOutput::Silent(original);
    return host->OpenStream(extra) || AudioInput::Open(*host, extra) || extra.Called ? 1 : 0;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
