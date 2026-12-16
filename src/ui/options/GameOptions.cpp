#include <foundry/ui/options/GameOptions.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/i18n/Message.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/options/SharedPages.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

#include <algorithm>
#include <cstring>

namespace foundry::ui::options
{
    namespace
    {
        using black::FrontEnd;

        /// Binds an integer to a setter expecting its new value.
        ///
        /// @param label Game string displayed beside the control.
        /// @param variable Name of the integer exposed to Apt.
        /// @param setter Callback updating the game, audio or profile.
        /// @param volume Persistent audio key for a percentage, empty for a profile switch.
        /// @return Control disabled when the current page group lacks either binding.
        /// @note The input and volume setters play the registered scroll sound themselves. They read
        ///       0x2F4148 and 0x2F4160 at the title and 0x2F4144 in Pause. SetMusicValue and SetSfxValue
        ///       convert a percentage to a gain at 0x11DC40 and 0x11DCF0.
        OptionRow Integer(std::string label, std::string_view variable, std::string_view setter, std::string_view volume = {})
        {
            const auto read = [key = game::NameHash(variable)]
            {
                return NativeOption::Integer(key);
            };
            const NativeOption write(setter);
            OptionRow row = OptionRow::Custom(std::move(label), [read, volume]
            {
                const auto value = read();
                if (!value)
                {
                    return std::string();
                }
                if (!volume.empty())
                {
                    return std::to_string(*value) + "%";
                }
                return std::string(*value ? "foundry-i18n/on" : "foundry-i18n/off");
            }, [read, write, volume](int direction)
            {
                const auto value = read();
                if (!value)
                {
                    return false;
                }
                const int next = volume.empty() ? !*value : std::clamp(*value + direction * 10, 0, 100);
                if (next == *value || !write.Call(next))
                    return false;
                if (!volume.empty())
                    GetRuntime().GetFeatures().GetSettings().SetInteger("audio", volume, next);
                return true;
            }, {});
            row.PlaysChangeSound = true;
            row.SetAvailable([read, write]
            {
                return read() && write.Available();
            });
            return row;
        }

        /// Uses the game's current soundtrack or play-mode caption.
        ///
        /// @param label Game string for this setting.
        /// @param variable Name bound to the UTF-16 display field.
        /// @param setter Native taking a signed step.
        /// @return Control following the game's own wraparound and music selection.
        /// @note ChangePlayMode and ChangeSoundtrack read FEFunctionParam2 at 0x11AFE7 and 0x11B12B.
        ///       Both play the scroll sound from 0x2F4160 (0x11AFF9 and 0x11B0F2).
        OptionRow Soundtrack(std::string label, std::string_view variable, std::string_view setter)
        {
            const NativeOption write(setter);
            OptionRow row = OptionRow::Custom(std::move(label), [key = game::NameHash(variable)]
            {
                return NativeOption::Text(key);
            }, [write](int direction)
            {
                return write.Call(0, direction);
            }, {});
            row.PlaysChangeSound = true;
            row.SetAvailable([write]
            {
                return write.Available();
            });
            return row;
        }

        /// Creates a profile action which runs only from its game page.
        ///
        /// @param label Text shown on the button.
        /// @param name Native installed by the memory-card group.
        /// @return Action using the game's own save and confirmation sequence.
        OptionRow ProfileAction(std::string label, std::string_view name)
        {
            const NativeOption function(name);
            auto row = OptionRow::Custom(std::move(label), {}, {}, [function]
            {
                return function.Call(0);
            });
            row.SetAvailable([function]
            {
                return function.Available() && FrontEnd::SamePage(FrontEnd::Get()->GetPage(), "ProfileOptions");
            });
            return row;
        }
    }

    std::string OptionCaption(std::string_view label)
    {
        if (label.starts_with('$'))
        {
            if (const auto text = screens::GameStringText::Lookup(screens::GameStringText::GetID(label)))
            {
                return i18n::Message::Upper(std::string_view(text.Get(), strnlen(text.Get(), 256)));
            }
        }
        return GetRuntime().GetTexts().Caption(label, true);
    }

    void AddGameOptions(OptionCatalog& catalog)
    {
        const auto input = catalog.Page(pages::Input.ID, std::string(pages::Input.Title), pages::Input.Order);
        input->Add(Integer("$FE_TOGGLECROUCH", "FEToggleCrouchFlag", "ToggleCrouchOnOff"), -3);
        input->Add(Integer("$FE_INVERTLOOK", "FEInvertLookFlag", "ToggleInvertLook"), -2);
        input->Add(Integer("$FE_VIBRATION", "FEVibration", "ToggleVibration"), -1);
        input->Add(ControllerSetup(), 1);

        const auto sound = catalog.Page(pages::Sound.ID, std::string(pages::Sound.Title), pages::Sound.Order);
        sound->Add(Integer("$FE_SFXVOLUME", "FESFXVolume", "SetSfxValue", "sfx_volume"), -2);
        sound->Add(Integer("$FE_MUSICVOLUME", "FEMusicVolume", "SetMusicValue", "music_volume"), -1);
        auto soundtrack = Soundtrack("$FE_CUSTOMSOUNDTRACK", "FE_SOUNDTRACKNAME", "ChangeSoundtrack");
        soundtrack.Menus = OptionMenus::Title;
        sound->Add(std::move(soundtrack), 73);
        auto mode = Soundtrack("$FE_PLAYMODE", "FE_PLAYMODE", "ChangePlayMode");
        mode.Menus = OptionMenus::Title;
        sound->Add(std::move(mode), 74);

        const auto profile = catalog.Page(pages::Profile.ID, std::string(pages::Profile.Title), pages::Profile.Order);
        profile->Menus = OptionMenus::Title;
        profile->Add(ProfileAction("$FE_NEW", "StartNewProfile"), 0);
        profile->Add(ProfileAction("$FE_LOAD", "StartLoadProfile"), 1);
        profile->Add(ProfileAction("$FE_SAVE", "StartSaveProfile"), 2);
        const NativeOption autosave("StartAutosaveSelect");
        auto toggle = OptionRow::Custom("$FE_AUTOSAVE", []
        {
            const auto* game = black::Game::Get();
            return game && game->Autosave ? "foundry-i18n/on" : "foundry-i18n/off";
        }, [autosave](int)
        {
            const auto* game = black::Game::Get();
            return game && autosave.Call(!game->Autosave);
        }, {});
        toggle.SetAvailable([autosave]
        {
            return autosave.Available() && FrontEnd::SamePage(FrontEnd::Get()->GetPage(), "ProfileOptions");
        });
        profile->Add(std::move(toggle), 3);
    }
}
