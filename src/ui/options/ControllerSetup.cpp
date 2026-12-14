#include <foundry/ui/options/GameOptions.hpp>

#include <foundry/game/NameHash.hpp>
#include <foundry/ui/options/NativeOption.hpp>

#include <array>
#include <optional>
#include <utility>

namespace foundry::ui::options
{
    namespace
    {
        /// A console input paired with the action label the game publishes for it.
        struct Control
        {
            std::string_view Label; ///< Physical input on the original controller.
            std::string_view Field; ///< Name in the front end's string table.
        };

        /// The order used by ChangeButtonAction at 0x1203F1 and ConfirmCustom at 0x113740.
        ///
        /// @note The profile maps actions to the Xbox controller. Host bindings independently
        ///       map a player's physical device to that controller.
        constexpr Control Controls[] = {
            { "LT", "FE_CCONF_L1ACTION" },
            { "WHITE", "FE_CCONF_L2ACTION" },
            { "RT", "FE_CCONF_R1ACTION" },
            { "BLACK", "FE_CCONF_R2ACTION" },
            { "Y", "FE_CCONF_NORTHACTION" },
            { "B", "FE_CCONF_EASTACTION" },
            { "A", "FE_CCONF_SOUTHACTION" },
            { "X", "FE_CCONF_WESTACTION" },
            { "LEFT STICK Y", "FE_CCONF_LSTICKVERTICLEACTION" },
            { "LEFT STICK X", "FE_CCONF_LSTICKHORIZONTALACTION" },
            { "LEFT STICK CLICK", "FE_CCONF_LSTICKCLICKACTION" },
            { "RIGHT STICK Y", "FE_CCONF_RSTICKVERTICLEACTION" },
            { "RIGHT STICK X", "FE_CCONF_RSTICKHORIZONTALACTION" },
            { "RIGHT STICK CLICK", "FE_CCONF_RSTICKCLICKACTION" },
            { "D-PAD UP", "FE_CCONF_DPADUPACTION" },
            { "D-PAD DOWN", "FE_CCONF_DPADDOWNACTION" },
            { "D-PAD LEFT", "FE_CCONF_DPADLEFTACTION" },
            { "D-PAD RIGHT", "FE_CCONF_DPADRIGHTACTION" },
        };

        /// Tracks uncommitted edits in the game's working layout.
        ///
        /// @note LaunchCustom reconstructs this table from the profile. ChangeButtonAction runs
        ///       BLACK's duplicate and missing-action checks. Only ConfirmCustom copies edits back.
        ///       Changing a preset or an action plays the scroll cue from 0x2F4148 at 0x11E18C and 0x1203AC.
        struct LayoutEdit
        {
            NativeOption Launch = NativeOption("LaunchCustom");                   ///< Populate the working layout.
            NativeOption Preset = NativeOption("ChangeControllerType");           ///< Cycle the game's presets.
            NativeOption Change = NativeOption("ChangeButtonAction");             ///< Step one action in the working layout.
            NativeOption Custom = NativeOption("SetControllerTypeToCustom");      ///< Select the profile's custom slot.
            NativeOption Confirm = NativeOption("ConfirmCustom");                 ///< Commit the validated layout.
            NativeOption Revert = NativeOption("RevertControllerConfig");         ///< Discard pending edits.
            std::uint32_t Unbound = game::NameHash("FEUnboundControlsExist");     ///< Missing required action.
            std::uint32_t Duplicate = game::NameHash("FEDuplicateControlsExist"); ///< Duplicate control assignment.
            std::uint32_t Warning = game::NameHash("FE_CCONF_WARNING");           ///< Original conflict explanation.
            std::optional<std::size_t> Edited;                                    ///< Last control changed, empty for a clean layout.

            /// @return Whether the title accepts the working layout.
            bool Valid() const
            {
                const auto missing = NativeOption::Integer(Unbound);
                const auto repeated = NativeOption::Integer(Duplicate);
                return missing && repeated && !*missing && !*repeated;
            }

            /// @return Whether the custom profile slot was updated.
            bool Apply()
            {
                if (!Edited || !Valid() || !Confirm.Available() || !Custom.Call() || !Confirm.Call())
                {
                    return false;
                }
                Edited.reset();
                return true;
            }

            /// @return Whether outstanding edits were discarded.
            bool Discard()
            {
                if (!Edited || !Revert.Call())
                {
                    return false;
                }
                Edited.reset();
                return true;
            }
        };
    }

    OptionRow ControllerSetup()
    {
        auto edit = std::make_shared<LayoutEdit>();
        auto page = std::make_shared<OptionPage>();
        page->Title = "$FE_CONTROLLERSETUPCUSTOM";
        page->Menus = OptionMenus::Title;
        page->Opened = [edit]
        {
            edit->Edited.reset();
            edit->Launch.Call();
        };
        page->Closed = [edit]
        {
            edit->Discard();
        };
        auto preset = OptionRow::Custom("foundry-input/preset", [edit, label = game::NameHash("FE_CCONF_TYPE")]
        {
            return edit->Edited ? OptionCaption("$FE_CCONF_CUSTOM") : NativeOption::Text(label);
        }, [edit](int direction)
        {
            return !edit->Edited && edit->Preset.Call(0, direction);
        }, {});
        preset.PlaysChangeSound = true;
        page->Add(std::move(preset), 0);
        for (std::size_t index = 0; index < std::size(Controls); ++index)
        {
            const Control& control = Controls[index];
            auto binding = OptionRow::Custom(std::string(control.Label), [edit, index, field = game::NameHash(control.Field)]
            {
                auto label = NativeOption::Text(field);
                if (edit->Edited == index && !edit->Valid())
                {
                    label = NativeOption::Text(edit->Warning) + "  /  " + label;
                }
                return label;
            }, [edit, index](int direction)
            {
                if (!edit->Change.Call(static_cast<int>(index), direction))
                {
                    return false;
                }
                edit->Edited = index;
                return true;
            }, {});
            binding.PlaysChangeSound = true;
            page->Add(std::move(binding), 1);
        }
        page->Actions[static_cast<std::size_t>(OptionCommand::Apply)] = { "foundry-display/apply", [edit]
        {
            return edit->Edited && edit->Valid();
        }, [edit]
        {
            return edit->Apply();
        } };
        page->Actions[static_cast<std::size_t>(OptionCommand::Defaults)] = { "$FE_REVERT", [edit]
        {
            return edit->Edited.has_value();
        }, [edit]
        {
            return edit->Discard();
        } };
        auto entry = OptionRow::Link("$FE_MANUALLYCONFIGURE", std::move(page));
        entry.SetAvailable([edit]
        {
            return edit->Launch.Available() && black::FrontEnd::SamePage(black::FrontEnd::Get()->GetPage(), "ControllerSetup");
        });
        return entry;
    }
}
