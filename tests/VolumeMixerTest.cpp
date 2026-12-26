#include <foundry/audio/VolumeMixer.hpp>
#include <foundry/black/Sound.hpp>
#include <foundry/settings/Settings.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <runner/tests/Suite.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace
{
    /// @param ok Result of one mixer check, including in release builds.
    /// @param message Description of the failed contract.
    void Check(bool ok, const char* message)
    {
        if (!ok)
        {
            std::fprintf(stderr, "mixer: %s\n", message);
            throw runner::tests::Failure{};
        }
    }
}

/// Exercises menu edits and preset changes without running BLACK.
///
/// @return Zero if only the expected gains changed.
static int Run()
{
    using foundry::audio::VolumeMixer;
    using namespace foundry::ui::options;
    const auto path = std::filesystem::temp_directory_path() / ("foundry-mix-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".json");
    foundry::Settings settings(path);
    OptionPage page;
    auto mixer = VolumeMixer::Create(settings, page);
    Check(page.Rows.size() == 12, "missing category");
    black::SoundMix mix = {};
    mix.Active = mix.Previous = 1;
    mix.Groups.fill({ 1.25f, 0.5f });
    mixer->Refresh(mix);
    mixer->Apply(mix);
    Check(mix.Previous == 1 && std::ranges::all_of(mix.Groups, [](auto group)
    {
        return group.Gain == 0.5f && group.Pitch == 1.25f;
    }),
          "default controls changed the native mix");

    const auto step = [&page](const std::string& key, int count)
    {
        auto row = std::ranges::find(page.Rows, "foundry-audio/" + key, &OptionRow::GetLabel);
        Check(row != page.Rows.end(), "missing slider");
        const int direction = count > 0 ? 1 : -1;
        while (count)
        {
            Check(row->Step(direction), "slider stopped early");
            count -= direction;
        }
        return &*row;
    };
    Check(!step("player_weapons", 20)->Step(1), "upper bound");
    Check(!step("speech", -20)->Step(-1), "lower bound");
    step("enemy_weapons", -10);
    mixer->Refresh(mix);
    Check(!mix.Previous && mix.Active == 1, "slider edit did not request fresh gains");
    mixer->Apply(mix);
    mix.Previous = mix.Active;
    mixer->Refresh(mix);
    Check(mix.Previous == 1, "repeated a refresh without a change");
    for (std::size_t i = 0; i < mix.Groups.size(); ++i)
    {
        float gain = 0.5f;
        if (i == 1)
            gain = 1.f;
        if (i >= 3 && i <= 5)
            gain = 0.25f;
        if (i == 9)
            gain = 0.f;
        Check(mix.Groups[i].Pitch == 1.25f && mix.Groups[i].Gain == gain, "wrong group, pitch or gain");
    }
    mix.Active = 0;
    mixer->Apply(mix);
    Check(mix.Groups[1].Gain == 1.f && mix.Groups[4].Gain == 0.25f, "applied twice without a preset");

    settings.Save();
    foundry::Settings restored(path);
    std::filesystem::remove(path);
    OptionPage next;
    auto saved = VolumeMixer::Create(restored, next);
    mix.Active = 3;
    mix.Groups.fill({ 0.9f, 0.125f });
    saved->Apply(mix);
    Check(mix.Groups[1].Gain == 0.25f && mix.Groups[9].Gain == 0.f && mix.Groups[3].Gain == 0.0625f, "lost saved levels or native ducking");
    step("speech", 20);
    mix.Groups.fill({ 1.f, 0.5f });
    mixer->Apply(mix);
    Check(mix.Groups[9].Gain == 0.5f, "unmute did not restore the fresh target");
    const auto& defaults = next.Actions[static_cast<std::size_t>(OptionCommand::Defaults)];
    Check(defaults.Run && defaults.Run(), "missing mixer reset");
    Check(std::ranges::all_of(next.Rows, [](const auto& row)
    {
        return row.GetValue() == "100%";
    }),
          "reset left a category changed");
    Check(restored.Integer("mixer", "speech", -1, -1, 200) == 100, "reset did not update preferences");
    return 0;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
