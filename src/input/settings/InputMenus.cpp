#include <foundry/input/settings/InputMenus.hpp>

#include <foundry/i18n/GameText.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/settings/Settings.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <foundry/ui/options/SharedPages.hpp>

#include <array>
#include <functional>
#include <span>
#include <string_view>
#include <utility>

namespace foundry::input
{
    namespace
    {
        /// Registry receiving the input pages.
        using ui::options::OptionCatalog;
        /// Page model shared by device submenus.
        using ui::options::OptionPage;
        /// Row model used for settings and bindings.
        using ui::options::OptionRow;

        /// String table key renamed for the new input page.
        ///
        /// @note BLACK looks up 0x9EECB8E3 for CONTROLLER SETUP.
        constexpr std::uint32_t ControlSetupText = 0x9EECB8E3;
        /// The KEYBOARD page's rows, KeyboardLayout::Actions' labels in its order.
        constexpr std::array<std::string_view, KeyboardLayout::ActionCount> KeyLabels = {
            "foundry-input/move_forward",
            "foundry-input/move_back",
            "foundry-input/strafe_left",
            "foundry-input/strafe_right",
            "foundry-input/walk",
            "foundry-input/crouch",
            "foundry-input/fire",
            "foundry-input/aim",
            "foundry-input/melee",
            "foundry-input/reload",
            "foundry-input/interact",
            "foundry-input/throw_grenade",
            "foundry-input/change_weapon_up",
            "foundry-input/change_weapon_down",
            "foundry-input/toggle_suppressor",
            "foundry-input/firing_mode_scope_zoom",
            "foundry-input/health_pack",
            "foundry-input/next_music_track",
            "foundry-input/objectives",
            "foundry-input/pause_menu",
            "foundry-input/toggle_hud",
            "foundry-input/look_up",
            "foundry-input/look_down",
            "foundry-input/look_left",
            "foundry-input/look_right",
        };

        /// The BUTTON BINDINGS page's rows, the game's actions in GamepadLayout's order.
        constexpr std::array<std::string_view, GamepadLayout::Count> ButtonLabels = {
            "foundry-input/reload",
            "foundry-input/melee",
            "foundry-input/interact",
            "foundry-input/toggle_suppressor",
            "foundry-input/black_button",
            "foundry-input/next_music_track",
            "foundry-input/throw_grenade",
            "foundry-input/fire",
            "foundry-input/firing_mode_scope_zoom",
            "foundry-input/health_pack",
            "foundry-input/change_weapon_down",
            "foundry-input/change_weapon_up",
            "foundry-input/pause_menu",
            "foundry-input/objectives",
            "foundry-input/crouch",
            "foundry-input/aim",
        };

        /// Associates a translated label with a setting.
        ///
        /// @tparam Control Option identifier used by the backing settings.
        template <class Control>
        struct ValueRow
        {
            std::string_view Label; ///< Qualified catalog key shown beside the value.
            Control Value;          ///< Setting selected by this row.
        };

        /// Builds a row that reads with step zero and advances on confirmation.
        ///
        /// @tparam Control Option identifier type.
        /// @tparam Describe Callable accepting a control and signed step.
        /// @param label Catalog key copied for display.
        /// @param control Setting to edit.
        /// @param describe Formatter and step handler copied into the callbacks.
        /// @return Row retaining the control and callbacks.
        template <class Control, class Describe>
        OptionRow MakeValueRow(std::string_view label, Control control, Describe describe)
        {
            return OptionRow::Custom(std::string(label), [describe, control]
            {
                return describe(control, 0);
            }, [describe, control](int direction)
            {
                describe(control, direction);
                return true;
            }, [describe, control]
            {
                describe(control, 1);
                return true;
            });
        }

        /// Adapts input preferences to the option row callback.
        ///
        /// @tparam Values Settings group providing Step.
        /// @param values Group that outlives the row.
        /// @return Callable retaining a reference to @p values.
        template <class Values>
        auto Stepper(Values& values)
        {
            return [&values](auto control, std::int32_t step)
            {
                return values.Step(control, step);
            };
        }

        /// Adapts gyro or trigger settings to the option row callback.
        ///
        /// @tparam Values Settings group providing Value.
        /// @param values Group that outlives the row.
        /// @return Callable retaining a reference to @p values.
        template <class Values>
        auto Describer(Values& values)
        {
            return [&values](auto control, std::int32_t step)
            {
                return values.Value(control, step);
            };
        }

        /// Creates an empty input options page with a close action.
        ///
        /// @param title Title or catalog key.
        /// @param closed Callback saved for page closure.
        /// @return Shared page ready for rows.
        std::shared_ptr<OptionPage> Page(std::string title, std::function<void()> closed)
        {
            auto made = std::make_shared<OptionPage>();
            made->Title = std::move(title);
            made->Closed = std::move(closed);
            return made;
        }
    }

    void InputMenus::Add(OptionCatalog& options, i18n::GameText& text)
    {
        const auto save = [this]
        {
            settings.Save();
        };
        constexpr auto InputPage = ui::options::pages::Input;
        auto input = options.Page(InputPage.ID, std::string(InputPage.Title), InputPage.Order);
        for (auto& page : { MousePage(), GeneralPage(), TriggerPage(), GyroPage() })
            input->Add(OptionRow::Link(page->Title, page), 0);
        input->Opened = [this]
        {
            Refresh();
        };
        input->Closed = save;
        text.Bind(ControlSetupText, "foundry-input/control_setup");
    }

    std::shared_ptr<OptionPage> InputMenus::MousePage()
    {
        using enum KeyboardSettings::Control;
        constexpr ValueRow<KeyboardSettings::Control> Rows[] = {
            { "foundry-input/horizontal_sensitivity", Horizontal },
            { "foundry-input/vertical_sensitivity", Vertical },
            { "foundry-input/aim_horizontal_sensitivity", AimHorizontal },
            { "foundry-input/aim_vertical_sensitivity", AimVertical },
            { "foundry-input/invert_x_axis", InvertX },
            { "foundry-input/invert_y_axis", InvertY },
            { "foundry-input/hold_to_aim", HoldAim },
        };
        auto made = Page("foundry-input/mouse", [this]
        {
            settings.Save();
        });
        auto& values = controls.GetKeyboardSettings().GetValues();
        for (const auto& row : Rows)
        {
            made->Rows.push_back(MakeValueRow(row.Label, row.Value, Stepper(values)));
        }
        made->Rows.push_back(MakeValueRow("foundry-input/walk_speed", WalkSpeed, Stepper(values)));
        made->Rows.push_back(OptionRow::Action("foundry-input/restore_defaults", [this]
        {
            controls.GetKeyboardSettings().GetValues().Reset();
        }));
        return made;
    }

    std::shared_ptr<OptionPage> InputMenus::GeneralPage()
    {
        using enum ControllerSettings::Control;
        constexpr ValueRow<ControllerSettings::Control> Rows[] = {
            { "foundry-input/horizontal_sensitivity", Horizontal },
            { "foundry-input/vertical_sensitivity", Vertical },
            { "foundry-input/aim_horizontal_sensitivity", AimHorizontal },
            { "foundry-input/aim_vertical_sensitivity", AimVertical },
            { "foundry-input/invert_x_axis", InvertX },
            { "foundry-input/hold_to_aim", HoldAim },
            { "foundry-input/aim_assist", AimAssist },
            { "foundry-input/deadzone", DeadZone },
            { "foundry-input/rumble_intensity", Rumble },
        };
        auto made = Page("foundry-input/controller", [this]
        {
            settings.Save();
        });
        auto& values = controls.GetControllerSettings().GetValues();
        for (const auto& row : Rows)
        {
            made->Rows.push_back(MakeValueRow(row.Label, row.Value, Stepper(values)));
        }
        made->Rows.push_back(OptionRow::Action("foundry-input/restore_defaults", [this]
        {
            controls.GetControllerSettings().GetValues().Reset();
        }));
        return made;
    }

    std::shared_ptr<OptionPage> InputMenus::TriggerPage()
    {
        using enum TriggerSettings::Control;
        constexpr ValueRow<TriggerSettings::Control> Rows[] = {
            { "foundry-input/enable_trigger_effects", Enabled },
            { "foundry-input/weapon", Weapon },
            { "foundry-input/aim_trigger_mode", AimMode },
            { "foundry-input/aim_activation_point", AimPoint },
            { "foundry-input/aim_resistance", Aim },
            { "foundry-input/fire_trigger_mode", FireMode },
            { "foundry-input/fire_activation_point", FirePoint },
            { "foundry-input/wait_for_trigger_resistance", FollowResistance },
            { "foundry-input/fire_resistance", Fire },
            { "foundry-input/recoil_strength", Recoil },
            { "foundry-input/pulse_of_shot_interval", Duration },
            { "foundry-input/kick_across_fire_point", CrossBreak },
        };
        auto made = Page("foundry-input/adaptive_triggers", [this]
        {
            settings.Save();
        });
        TriggerSettings& values = controls.GetTriggerSettings();
        for (const auto& row : Rows)
        {
            made->Rows.push_back(MakeValueRow(row.Label, row.Value, Describer(values)));
        }
        made->Rows.push_back(OptionRow::Action("foundry-input/restore_defaults", [this]
        {
            controls.GetTriggerSettings().Reset();
        }));
        return made;
    }

    std::shared_ptr<OptionPage> InputMenus::GyroPage()
    {
        using enum GyroSettings::Control;
        constexpr ValueRow<GyroSettings::Control> Rows[] = {
            { "foundry-input/gyro_aiming", Enabled },
            { "foundry-input/gyro_sensitivity", Sensitivity },
            { "foundry-input/gyro_axis", Axis },
            { "foundry-input/gyro_button", Button },
            { "foundry-input/gyro_button_mode", Mode },
            { "foundry-input/recenter_button", Recenter },
            { "foundry-input/calibrate_gyro", Calibrate },
            { "foundry-input/gyro_activation", Activation },
            { "foundry-input/gyro_aim_gain", Precision },
            { "foundry-input/gyro_invert_pitch", InvertPitch },
            { "foundry-input/gyro_invert_yaw", InvertYaw },
            { "foundry-input/gyro_invert_roll", InvertRoll },
            { "foundry-input/gyro_dead_zone", DeadZone },
        };
        auto made = Page("foundry-input/gyro", [this]
        {
            settings.Save();
        });
        GyroSettings& values = controls.GetGyro();
        for (const auto& row : Rows)
        {
            made->Rows.push_back(MakeValueRow(row.Label, row.Value, Describer(values)));
        }
        made->Rows.push_back(OptionRow::Action("foundry-input/restore_defaults", [this]
        {
            controls.GetGyro().Reset();
        }));
        return made;
    }

    void InputMenus::Refresh()
    {
        mods = ModAction::GetBindings();
    }

    std::size_t InputMenus::Count(bool keyboard) const noexcept
    {
        return (keyboard ? KeyLabels.size() : ButtonLabels.size()) + mods.size();
    }

    std::string_view InputMenus::Label(bool keyboard, std::size_t index) const noexcept
    {
        if (index >= Count(keyboard))
            return {};
        const auto labels = keyboard ? std::span<const std::string_view>(KeyLabels) : std::span<const std::string_view>(ButtonLabels);
        return index < labels.size() ? labels[index] : std::string_view(mods[index - labels.size()].Label);
    }

    KeyChord InputMenus::Keys(std::size_t index, unsigned slot) const
    {
        if (index < KeyLabels.size())
            return controls.GetMapping().GetChord(index, slot);
        return slot == 0 ? ModAction::GetKeys(index - KeyLabels.size()) : KeyChord();
    }

    ButtonMask InputMenus::Buttons(std::size_t index) const
    {
        return index < ButtonLabels.size() ? controls.GetBindings().GetButtons(index) : ModAction::GetButtons(index - ButtonLabels.size());
    }

    bool InputMenus::SetKeys(std::size_t index, unsigned slot, KeyChord keys)
    {
        if (index < KeyLabels.size())
            return controls.GetMapping().ChangeChord(index, keys, static_cast<int>(slot));
        if (slot || index >= Count(true))
            return false;
        ModAction::SetKeys(index - KeyLabels.size(), keys);
        return true;
    }

    bool InputMenus::SetButtons(std::size_t index, ButtonMask buttons)
    {
        if (index < ButtonLabels.size())
            return controls.GetBindings().Change(index, buttons);
        if (!ValidButtons(buttons) || index >= Count(false))
            return false;
        ModAction::SetButtons(index - ButtonLabels.size(), buttons);
        return true;
    }

    std::optional<std::size_t> InputMenus::GetGesture(std::size_t gesture) const
    {
        const auto id = controls.GetBindings().GetGesture(gesture);
        if (id.size() == 1)
        {
            const auto index = GamepadLayout::Buttons.find(id.front());
            if (index != std::string_view::npos)
                return index;
        }
        else if (!id.empty())
        {
            for (std::size_t i = 0; i < mods.size(); ++i)
                if (ModAction::GetID(i) == id)
                    return i + ButtonLabels.size();
        }
        return std::nullopt;
    }

    void InputMenus::SetGesture(std::size_t gesture, std::optional<std::size_t> index)
    {
        auto& bindings = controls.GetBindings();
        if (!index)
            bindings.SetGesture(gesture, {});
        else if (*index < ButtonLabels.size())
            bindings.SetGesture(gesture, GamepadLayout::Buttons.substr(*index, 1));
        else if (*index < Count(false))
            bindings.SetGesture(gesture, ModAction::GetID(*index - ButtonLabels.size()));
    }

    void InputMenus::Reset(bool keyboard)
    {
        if (keyboard)
            controls.GetMapping().Reset();
        else
            controls.GetBindings().Reset();
        ModAction::Reset(keyboard);
        settings.Save();
    }
}
