#include <foundry/black/FirstPersonFile.hpp>
#include <foundry/black/WaveBank.hpp>

#include <runner/tests/Suite.hpp>

#include <array>
#include <cstring>
#include <limits>

namespace
{
    using namespace black;
    using runner::tests::Suite;

    /// Dictionary with unordered actions and intentionally unaligned offsets.
    struct Clip
    {
        AnimationTrack Track = {};            ///< Unrelocated track.
        std::array<std::byte, 140> Bank = {}; ///< Synthetic event table and text.

        /// Build two weapon markers and an earlier unrelated sound.
        Clip()
        {
            Track.Triggers = 17;
            Track.TriggerCount = 3;
            Write(0, { 77, 91, 0, 69 });
            Write(1, { 12, 111, 0, 69 });
            Write(2, { 42, 91, 0, 69 });
            AnimationArgument argument = {};
            argument.Format = 2;
            argument.Text = 133;
            std::memcpy(Bank.data() + 69, &argument, sizeof(argument));
            std::memcpy(Bank.data() + 91, "animtrigger:weapon", sizeof("animtrigger:weapon"));
            std::memcpy(Bank.data() + 111, "animtrigger:gunaudio", sizeof("animtrigger:gunaudio"));
            std::memcpy(Bank.data() + 133, "reload", sizeof("reload"));
        }

        /// @param index Table position.
        /// @param trigger Serialized test record.
        void Write(unsigned index, AnimationTrigger trigger)
        {
            std::memcpy(Bank.data() + Track.Triggers + index * sizeof(trigger), &trigger, sizeof(trigger));
        }

        /// @return First reload marker in the synthetic bank.
        std::optional<float> Reload() const
        {
            return Track.FindTrigger(Bank, "animtrigger:weapon", "reload");
        }
    };

    /// Match both channel and entire argument, independently of event order.
    void Lookup()
    {
        Clip clip;
        RUNNER_CHECK(clip.Reload() == 42.f);
        RUNNER_CHECK(clip.Track.FindTrigger(clip.Bank, "animtrigger:gunaudio", "reload") == 12.f);
        RUNNER_CHECK(!clip.Track.FindTrigger(clip.Bank, "animtrigger:weapon", "reloa"));
        RUNNER_CHECK(!clip.Track.FindTrigger(clip.Bank, "animtrigger", "reload"));
        clip.Write(1, { 0, 91, 0, 69 });
        RUNNER_CHECK(clip.Reload() == 0.f);
    }

    /// No truncated prefix can reach the last byte of the argument.
    void Bounds()
    {
        Clip clip;
        for (std::size_t size = 0; size < clip.Bank.size(); ++size)
            RUNNER_CHECK(!clip.Track.FindTrigger(std::span(clip.Bank).first(size), "animtrigger:weapon", "reload"));
        clip.Write(1, { 55, 91, 0, 0xFFFFFFFFu });
        RUNNER_CHECK(!clip.Reload());
        clip.Write(1, { 55, 91, 0, 130 });
        RUNNER_CHECK(!clip.Reload());
        clip.Write(1, { 55, 91, 0, 69 });
        clip.Track.TriggerCount = 0xFFFFFFFFu;
        RUNNER_CHECK(!clip.Reload());
        clip.Track.TriggerCount = 1;
        clip.Track.Triggers = 0xFFFFFFFEu;
        RUNNER_CHECK(!clip.Reload());
    }

    /// Invalid event times cannot create an instantaneous or infinite action.
    void Times()
    {
        Clip clip;
        for (const float frame : { -1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() })
        {
            clip.Write(1, { frame, 91, 0, 69 });
            RUNNER_CHECK(!clip.Reload());
        }
    }

    /// A primary report with two frames of sector padding before the alternate recording.
    void Report()
    {
        constexpr auto key = *ResourceKey::Encode("GRL0");
        std::array<std::byte, 160> file = {};
        const auto write = [&](std::size_t at, std::uint32_t value)
        {
            std::memcpy(file.data() + at, &value, sizeof(value));
        };
        constexpr std::size_t start = 81;
        write(0x18, 9);
        write(0x38, start);
        write(0x3C, start + 52);
        write(0x40, 150);
        std::memcpy(file.data() + start, "RIFF", 4);
        write(start + 4, 40);
        std::memcpy(file.data() + start + 8, "WAVEfmt ", 8);
        write(start + 16, 16);
        write(start + 20, 0x00010001);
        write(start + 24, 48000);
        write(start + 28, 96000);
        write(start + 32, 0x00100002);
        std::memcpy(file.data() + start + 36, "data", 4);
        write(start + 40, 8);
        const auto wave = WaveBank::ReadReport(file, key);
        RUNNER_CHECK(wave && wave->Key == key && wave->Encoding == WaveBank::Codec::PCM);
        RUNNER_CHECK(wave->Rate == 48000 && wave->Bits == 16 && wave->Channels == 1);
        RUNNER_CHECK(wave->Data.data() == file.data() + start + 44 && wave->Data.size() == 8);
        RUNNER_CHECK(!WaveBank::ReadReport(file, 0));
        for (std::size_t size = 0; size < 150; ++size)
            RUNNER_CHECK(!WaveBank::ReadReport(std::span(file).first(size), key));
        for (const auto offset : { 0x18u, 0x38u, 0x3Cu, 0x40u, 81u, 89u, 97u, 101u, 105u, 109u, 113u, 117u, 121u })
        {
            const auto saved = file;
            write(offset, 0);
            RUNNER_CHECK(!WaveBank::ReadReport(file, key));
            file = saved;
        }
        for (const auto bytes : { 2u, 7u, 10u, 0xFFFFFFFFu })
        {
            write(start + 40, bytes);
            RUNNER_CHECK(!WaveBank::ReadReport(file, key));
        }
    }

    /// One wave with an unaligned directory link, embedded or supplied separately.
    void Samples()
    {
        constexpr std::size_t DirectorySize = 0xC0;
        std::array<std::byte, DirectorySize + 36> file = {};
        const auto write = [&](std::size_t at, std::uint32_t value)
        {
            std::memcpy(file.data() + at, &value, sizeof(value));
        };
        write(0, 0x809);
        write(8, DirectorySize);
        write(0x38, 0x41);
        write(0x3C, 0x41);
        write(0x41, 0x38);
        write(0x45, 0x38);
        write(0x49, 0x50);
        write(0x54, 0xB0);
        write(0x60, 24000);
        write(0x64, 4);
        write(0x68, 36);
        write(0x6C, 0x0104);
        std::memcpy(file.data() + 0xB0, "clip0", 6);
        const auto index = std::span(file).first(DirectorySize);
        const auto data = std::span(file).subspan(DirectorySize);
        for (const auto& bank : { WaveBank::Read(file), WaveBank::Read(index, data) })
        {
            RUNNER_CHECK(bank && bank->size() == 1);
            const auto& wave = bank->front();
            RUNNER_CHECK(wave.Key == *ResourceKey::Encode("clip0") && wave.Encoding == WaveBank::Codec::ADPCM);
            RUNNER_CHECK(wave.Channels == 1 && wave.Bits == 4 && wave.Rate == 24000);
            RUNNER_CHECK(wave.Data.data() == data.data() && wave.Data.size() == 36);
        }
        for (std::size_t size = 0; size < file.size(); ++size)
            RUNNER_CHECK(!WaveBank::Read(std::span(file).first(size)));
        write(0x45, 0x41);
        RUNNER_CHECK(!WaveBank::Read(file));
        write(0x45, 0x38);
        write(0x9C, 0xFFFFFFFFu);
        RUNNER_CHECK(!WaveBank::Read(file));
        write(0x9C, 0);
        write(0x54, DirectorySize - 1);
        file[DirectorySize - 1] = std::byte{ 65 };
        RUNNER_CHECK(!WaveBank::Read(file));
    }

    const Suite Reports(BRUNNER_TEST_NAME, "reports", Report); ///< Standalone RIFF sections.
    const Suite Banks(BRUNNER_TEST_NAME, "samples", Samples);  ///< Embedded and split wave dictionaries.
    const Suite Names(BRUNNER_TEST_NAME, "markers", Lookup);   ///< Event selection.
    const Suite Extent(BRUNNER_TEST_NAME, "offsets", Bounds);  ///< Untrusted offsets.
    const Suite Time(BRUNNER_TEST_NAME, "times", Times);       ///< Event time validation.
}
