#include <foundry/audio/VolumeMixer.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/black/Sound.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/settings/Settings.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>

#include <algorithm>
#include <string>
#include <string_view>

namespace foundry::audio
{
    namespace
    {
        /// One menu row controlling one or more native volume groups.
        struct Control
        {
            std::string_view Key; ///< Mixer preference and translation suffix.
            std::size_t First;    ///< First group controlled by the row.
            std::size_t Count;    ///< Number of consecutive groups.
        };

        /// @note BLACK registers the VG names from 0x2AB478 through 0x2AB4BC at
        ///       0x143DF3. Player fire selects 1 at 0x14CC43. Enemy weapons have
        ///       three priority groups. Speech uses 9 and enemy speech 10 at
        ///       0x144261–0x1442A8. Group 17 has the game's own music slider.
        constexpr Control Controls[] = {
            { "player_weapons", 1, 1 },
            { "squad_weapons", 6, 1 },
            { "enemy_weapons", 3, 3 },
            { "speech", 9, 1 },
            { "enemy_speech", 10, 1 },
            { "explosions", 8, 1 },
            { "bullet_bys", 15, 1 },
            { "ambience", 7, 1 },
            { "foley", 12, 2 },
            { "player_impacts", 2, 1 },
            { "enemy_impacts", 14, 1 },
            { "hud", 16, 1 }
        };

        /// @note 0x143D4A checks whether the preset mask changed. The call at
        ///       0x143D67 rewrites every gain for a nonempty mask, leaving ESI
        ///       pointing at the mix. 0x143D6C then records the mask for next time.
        constexpr game::CodeSite CheckPresets = { 0x00143D4A, "8B 8E 90 00 00 00 3B 8E 94 00 00 00 5F 5D 5B 75 0A 8A 86 9C 00 00 00 84 C0 75 13 8B C6 E8 ? ? ? ?" };
        /// The end of the rebuild, before any fade reads the new targets.
        constexpr game::CodeSite TargetsReady = { 0x00143D6C, "8B 96 90 00 00 00 89 96 94 00 00 00 FE 8E 9C 00 00 00 C3" };
        /// Check the target layout and the number of groups before exposing the controls.
        constexpr game::CodeSite GroupCount = { 0x001439ED, "C7 44 24 18 12 00 00 00 EB 04" };
        /// The gain store to the second float of the target.
        constexpr game::CodeSite StoreGain = { 0x00143ADC, "89 56 04 03 C1 F3 0F 10 04 85 ? ? ? ? 8B 44 24 1C" };

        /// @param context Title state at either mix update site.
        /// @return The mission's active mixer in ESI.
        black::SoundMix& CurrentMix(bjit::hook::InstructionContext& context)
        {
            return *bjit::guest::ToPointer<black::SoundMix>(context.GetRegister(bjit::guest::Register::ESI));
        }
    }

    VolumeMixer::VolumeMixer() noexcept
    {
        levels.fill(100);
    }

    bool VolumeMixer::Install(HookGroup& hooks, bjit::guest::Machine& machine, Settings& settings, ui::options::OptionPage& page)
    {
        constexpr std::array Sites = { CheckPresets, TargetsReady, GroupCount, StoreGain };
        if (!game::Present(game::CodeSearch(machine), "volume mixer", Sites))
            return false;

        auto mixer = Create(settings, page);
        hooks.HookInstruction(CheckPresets.Address, [mixer](bjit::hook::InstructionContext& context)
        {
            if (mixer->changed)
                mixer->Refresh(CurrentMix(context));
        });
        hooks.HookInstruction(TargetsReady.Address, [mixer](bjit::hook::InstructionContext& context)
        {
            mixer->Apply(CurrentMix(context));
        });
        return true;
    }

    std::shared_ptr<VolumeMixer> VolumeMixer::Create(Settings& settings, ui::options::OptionPage& page)
    {
        auto mixer = std::make_shared<VolumeMixer>();
        std::int32_t order = 0;
        for (const auto& control : Controls)
        {
            constexpr std::int32_t Maximum = 200;
            const auto percent = static_cast<std::int32_t>(settings.Integer("mixer", control.Key, 100, 0, Maximum));
            std::fill_n(mixer->levels.begin() + control.First, control.Count, percent);
            page.Add(ui::options::OptionRow::Range("foundry-audio/" + std::string(control.Key), 0, Maximum, 5, "%", [mixer, control]
            {
                return mixer->levels[control.First];
            }, [mixer, control, &settings](std::int32_t value)
            {
                std::fill_n(mixer->levels.begin() + control.First, control.Count, value);
                mixer->changed = true;
                settings.SetInteger("mixer", control.Key, value);
            }),
                     order++);
        }
        page.Actions[static_cast<std::size_t>(ui::options::OptionCommand::Defaults)] = { "foundry-display/defaults", {}, [mixer, &settings]
        {
            mixer->levels.fill(100);
            for (const auto& control : Controls)
                settings.SetInteger("mixer", control.Key, 100);
            mixer->changed = true;
            return true;
        } };
        return mixer;
    }

    void VolumeMixer::Refresh(black::SoundMix& mix) noexcept
    {
        if (changed && mix.Active)
        {
            // Invalidate the comparison once. BLACK captures the current fade
            // as its starting point and restores Previous after the rebuild.
            mix.Previous = 0;
            changed = false;
        }
    }

    void VolumeMixer::Apply(black::SoundMix& mix) const noexcept
    {
        static_assert(std::tuple_size_v<decltype(levels)> == std::tuple_size_v<decltype(mix.Groups)>);
        // With no active presets BLACK returns without rewriting the targets.
        if (!(mix.Active & 0x1FFFFu))
            return;
        for (std::size_t i = 0; i < mix.Groups.size(); ++i)
            mix.Groups[i].Gain *= static_cast<float>(levels[i]) / 100.f;
    }
}
