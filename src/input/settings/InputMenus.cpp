#include <foundry/input/settings/InputMenus.hpp>

#include <foundry/i18n/GameText.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/settings/Settings.hpp>
#include <foundry/ui/options/GameRows.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>

#include <array>
#include <functional>
#include <string_view>
#include <utility>

namespace foundry::input
{
    namespace
    {
        using fixes::layout::MenuInput;
        using ui::options::OptionCatalog;
        using ui::options::OptionMenus;
        using ui::options::OptionPage;
        using ui::options::OptionRow;

        // The game's text of its CONTROLLER SETUP.
        constexpr std::uint32_t ControlSetupText = 0x9EECB8E3;
        // The pause menu's CONTROL SETUP entry, first of the setup pages, as the title menu
        // lists its CONTROLLER SETUP.
        constexpr std::string_view ControlSetupPage = "foundry-input.control_setup";
        constexpr std::int32_t ControlSetupOrder = 0;
        // The pause menu's own TOGGLE CROUCH, INVERT LOOK and VIBRATION, by their index in
        // its layout's stock rows: the controls' page takes them, as the title menu's
        // CONTROLLER SETUP has them.
        // The game's controls, ahead of the runtime's rows.
        constexpr std::int32_t ToggleCrouchOrder = -3;
        constexpr std::int32_t InvertLookOrder = -2;
        constexpr std::int32_t VibrationOrder = -1;

        // The KEYBOARD page's rows, KeyboardLayout::Actions' labels in its order.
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

        // The BUTTON BINDINGS page's rows, the game's actions in GamepadLayout's order.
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

        template <class Control>
        struct ValueRow
        {
            std::string_view Label;
            Control Value;
        };

        // A row of one of the settings, which describe(control, step) steps and shows.
        template <class Control, class Describe>
        OptionRow valueRow(std::string_view label, Control control, Describe describe)
        {
            return OptionRow::custom(std::string(label), [describe, control]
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

        // valueRow's describe for InputPreferences.
        template <class Values>
        auto stepper(Values& values)
        {
            return [&values](auto control, std::int32_t step)
            {
                return values.step(control, step);
            };
        }

        // valueRow's describe for the gyro's and the triggers' settings.
        template <class Values>
        auto describer(Values& values)
        {
            return [&values](auto control, std::int32_t step)
            {
                return values.value(control, step);
            };
        }

        std::shared_ptr<OptionPage> page(std::string title, std::function<void()> closed)
        {
            auto made = std::make_shared<OptionPage>();
            made->Title = std::move(title);
            made->Closed = std::move(closed);
            return made;
        }
    }

    void InputMenus::add(OptionCatalog& options, i18n::GameText& text)
    {
        const auto save = [this]
        {
            m_Settings.save();
        };
        auto desktop = page("foundry-input/mouse_and_keyboard", save);
        desktop->Rows.push_back(OptionRow::link("foundry-input/mouse", mousePage()));
        desktop->Rows.push_back(OptionRow::link("foundry-input/keyboard", keyboardPage()));
        desktop->Rows.push_back(OptionRow::action("foundry-input/restore_defaults", [this]
        {
            resetKeyboard();
        }));
        auto controller = page("foundry-input/controller", save);
        controller->Rows.push_back(OptionRow::link("GENERAL", generalPage()));
        controller->Rows.push_back(OptionRow::link("foundry-input/adaptive_triggers", triggerPage()));
        controller->Rows.push_back(OptionRow::link("foundry-input/button_bindings", bindingPage()));
        controller->Rows.push_back(OptionRow::link("foundry-input/gyro", gyroPage()));
        controller->Rows.push_back(OptionRow::action("foundry-input/restore_defaults", [this]
        {
            resetController();
        }));
        auto input = options.page(ControlSetupPage, "foundry-input/control_setup", ControlSetupOrder);
        input->Rows.push_back(OptionRow::link("foundry-input/mouse_and_keyboard", desktop));
        input->Rows.push_back(OptionRow::link("foundry-input/controller", controller));
        input->Closed = save;
        // The game's own controls lead it, as its pause menu has them.
        input->add(ui::options::gameToggle("$FE_TOGGLECROUCH", "FEToggleCrouchFlag", "ToggleCrouchOnOff"), ToggleCrouchOrder);
        input->add(ui::options::gameToggle("$FE_INVERTLOOK", "FEInvertLookFlag", "ToggleInvertLook"), InvertLookOrder);
        input->add(ui::options::gameToggle("$FE_VIBRATION", "FEVibration", "ToggleVibration"), VibrationOrder);
        text.bind(ControlSetupText, "foundry-input/control_setup");
    }

    std::shared_ptr<OptionPage> InputMenus::mousePage()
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
        auto made = page("foundry-input/mouse", [this]
        {
            m_Settings.save();
        });
        auto& values = m_Controls.keyboardSettings().values();
        for (const auto& row : Rows)
        {
            made->Rows.push_back(valueRow(row.Label, row.Value, stepper(values)));
        }
        return made;
    }

    std::string InputMenus::keyLabel(std::size_t action) const
    {
        std::string label = m_Controls.mapping().labels(action);
        for (char& character : label)
        {
            character = character == ',' ? '/' : static_cast<char>(character >= 'a' && character <= 'z' ? character - 'a' + 'A' : character);
        }
        return label;
    }

    std::shared_ptr<OptionPage> InputMenus::keyboardPage()
    {
        auto made = page("foundry-input/keyboard", [this]
        {
            release();
            m_Settings.save();
        });
        made->Opened = [this]
        {
            release();
            m_DeleteHeld = m_Controls.keys().held(keys::Delete);
        };
        made->Command = [this](std::size_t row, MenuInput input)
        {
            return keyboardCommand(row, input);
        };
        for (std::size_t action = 0; action < KeyboardLayout::ActionCount; action++)
        {
            made->Rows.push_back(OptionRow::custom(std::string(KeyLabels[action]), [this, action]() -> std::string
            {
                if (m_Key == action && (m_Capture == Capture::Release || m_Capture == Capture::Listen))
                {
                    return "foundry-input/press_a_key";
                }
                std::string label = keyLabel(action);
                return label.empty() ? "foundry-i18n/unbound" : label;
            }, [](int)
            {
                return false;
            }, [this, action]
            {
                m_Key = action;
                m_Capture = Capture::Release;
                return true;
            }));
        }
        auto& values = m_Controls.keyboardSettings().values();
        made->Rows.push_back(valueRow("foundry-input/walk_speed", KeyboardSettings::Control::WalkSpeed, stepper(values)));
        return made;
    }

    bool InputMenus::keyboardCommand(std::size_t row, MenuInput input)
    {
        const DesktopKeys& keys = m_Controls.keys();
        const bool deleted = keys.held(keys::Delete);
        const bool clear = deleted && !m_DeleteHeld;
        m_DeleteHeld = deleted;
        if (m_Capture == Capture::Idle)
        {
            m_Controls.window().setInputReserved(false);
            if (!clear || row >= KeyboardLayout::ActionCount)
            {
                return false;
            }
            m_Controls.mapping().clear(row);
            return true;
        }
        const KeyCode key = keys.pressed();
        if (m_Capture == Capture::Listen && key != 0)
        {
            // Escape cancels.
            if (key != keys::Escape)
            {
                m_Controls.mapping().change(m_Key, key, 0);
            }
            m_Capture = Capture::Finish;
        }
        else if (input == MenuInput::Back)
        {
            m_Capture = key != 0 ? Capture::Finish : Capture::Idle;
        }
        else if (key == 0 && m_Capture == Capture::Release)
        {
            m_Capture = Capture::Listen;
        }
        else if (key == 0 && m_Capture == Capture::Finish)
        {
            m_Capture = Capture::Idle;
        }
        m_Controls.window().setInputReserved(m_Capture != Capture::Idle);
        return true;
    }

    std::shared_ptr<OptionPage> InputMenus::generalPage()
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
        auto made = page("GENERAL", [this]
        {
            m_Settings.save();
        });
        auto& values = m_Controls.controllerSettings().values();
        for (const auto& row : Rows)
        {
            made->Rows.push_back(valueRow(row.Label, row.Value, stepper(values)));
        }
        return made;
    }

    std::shared_ptr<OptionPage> InputMenus::triggerPage()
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
        auto made = page("foundry-input/adaptive_triggers", [this]
        {
            m_Settings.save();
        });
        TriggerSettings& values = m_Controls.triggerSettings();
        for (const auto& row : Rows)
        {
            made->Rows.push_back(valueRow(row.Label, row.Value, describer(values)));
        }
        return made;
    }

    std::shared_ptr<OptionPage> InputMenus::gyroPage()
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
        auto made = page("foundry-input/gyro", [this]
        {
            m_Settings.save();
        });
        GyroSettings& values = m_Controls.gyro();
        for (const auto& row : Rows)
        {
            made->Rows.push_back(valueRow(row.Label, row.Value, describer(values)));
        }
        return made;
    }

    std::shared_ptr<OptionPage> InputMenus::bindingPage()
    {
        auto made = page("foundry-input/button_bindings", [this]
        {
            release();
            m_Settings.save();
        });
        made->Opened = [this]
        {
            release();
        };
        made->Command = [this](std::size_t, MenuInput)
        {
            return bindingCommand();
        };
        for (std::size_t index = 0; index < ButtonLabels.size(); index++)
        {
            const auto action = static_cast<std::int32_t>(index);
            made->Rows.push_back(OptionRow::custom(std::string(ButtonLabels[index]), [this, action]
            {
                return m_Button == action ? std::string("foundry-input/press_a_button") : std::string(m_Controls.artwork().action(action).Label);
            }, [](int)
            {
                return false;
            }, [this, action]
            {
                m_Button = action;
                m_ButtonCapture = {};
                return true;
            }));
        }
        return made;
    }

    bool InputMenus::bindingCommand()
    {
        if (m_Button < 0)
        {
            m_Controls.window().setInputReserved(false);
            return false;
        }
        m_Controls.bindings().capture(m_ButtonCapture, m_Button);
        if (m_ButtonCapture.Done)
        {
            m_Button = -1;
        }
        m_Controls.window().setInputReserved(m_Button >= 0);
        return true;
    }

    void InputMenus::release()
    {
        m_Capture = Capture::Idle;
        m_Button = -1;
        m_Controls.window().setInputReserved(false);
    }

    void InputMenus::resetKeyboard()
    {
        m_Controls.keyboardSettings().values().reset();
        m_Controls.mapping().reset();
        m_Settings.save();
    }

    void InputMenus::resetController()
    {
        m_Controls.controllerSettings().values().reset();
        m_Controls.gyro().reset();
        m_Controls.triggerSettings().reset();
        m_Controls.bindings().reset();
        m_Settings.save();
    }
}
