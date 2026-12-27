#include <foundry/black/FirstPersonFile.hpp>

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

    const Suite Names(BRUNNER_TEST_NAME, "markers", Lookup);  ///< Event selection.
    const Suite Extent(BRUNNER_TEST_NAME, "offsets", Bounds); ///< Untrusted offsets.
    const Suite Time(BRUNNER_TEST_NAME, "times", Times);      ///< Event time validation.
}
