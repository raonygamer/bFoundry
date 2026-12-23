#include <foundry/input/settings/InputMenus.hpp>

#include <foundry/i18n/GameText.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/settings/Settings.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <foundry/ui/options/SharedPages.hpp>

#include <array>
#include <functional>
#include <string_view>
#include <utility>

namespace foundry::input
{
    namespace
    {
        /// Commands delivered to the binding pages by BLACK.
        using black::MenuInput;
        /// Registry receiving the input pages.
        using ui::options::OptionCatalog;
        /// Menu navigation service used by input settings.
        using ui::options::OptionMenus;
        /// Page model shared by device submenus.
        using ui::options::OptionPage;
        /// Row model used for settings and bindings.
        using ui::options::OptionRow;

        /// String table key renamed for the new input page.
        ///
        /// @note BLACK looks up 0x9EECB8E3 for CONTROLLER SETUP.
        constexpr std::uint32_t ControlSetupText = 0x9EECB8E3;
        /// Custom desktop actions follow the title bindings and walk speed.
        constexpr std::size_t FirstModKey = KeyboardLayout::ActionCount + 1;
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
        auto desktop = Page("foundry-input/mouse_and_keyboard", save);
        desktop->Rows.push_back(OptionRow::Link("foundry-input/mouse", MousePage()));
        desktop->Rows.push_back(OptionRow::Link("foundry-input/keyboard", KeyboardPage()));
        desktop->Rows.push_back(OptionRow::Action("foundry-input/restore_defaults", [this]
        {
            ResetKeyboard();
        }));
        auto controller = Page("foundry-input/controller", save);
        controller->Rows.push_back(OptionRow::Link("GENERAL", GeneralPage()));
        controller->Rows.push_back(OptionRow::Link("foundry-input/adaptive_triggers", TriggerPage()));
        controller->Rows.push_back(OptionRow::Link("foundry-input/button_bindings", BindingPage()));
        controller->Rows.push_back(OptionRow::Link("foundry-input/gyro", GyroPage()));
        controller->Rows.push_back(OptionRow::Action("foundry-input/restore_defaults", [this]
        {
            ResetController();
        }));
        constexpr auto InputPage = ui::options::pages::Input;
        auto input = options.Page(InputPage.ID, std::string(InputPage.Title), InputPage.Order);
        input->Add(OptionRow::Link("foundry-input/mouse_and_keyboard", desktop), 0);
        input->Add(OptionRow::Link("foundry-input/controller", controller), 0);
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
        return made;
    }

    std::string InputMenus::KeyLabel(std::size_t action) const
    {
        std::string label = action >= FirstModKey ? controls.GetKeys().Label(ModAction::GetKey(action - FirstModKey)) : controls.GetMapping().Labels(action);
        for (char& character : label)
        {
            character = character == ',' ? '/' : static_cast<char>(character >= 'a' && character <= 'z' ? character - 'a' + 'A' : character);
        }
        return label;
    }

    std::shared_ptr<OptionPage> InputMenus::KeyboardPage()
    {
        auto made = Page("foundry-input/keyboard", [this]
        {
            Release();
            settings.Save();
        });
        made->Command = [this](std::size_t row, MenuInput input)
        {
            return KeyboardCommand(row, input);
        };
        const auto add = [this, page = made.get()](std::size_t action, std::string_view labelKey)
        {
            page->Rows.push_back(OptionRow::Custom(std::string(labelKey), [this, action]() -> std::string
            {
                if (key == action && (capture == Capture::Release || capture == Capture::Listen))
                {
                    return "foundry-input/press_a_key";
                }
                std::string label = KeyLabel(action);
                return label.empty() ? "foundry-i18n/unbound" : label;
            }, {}, [this, action]
            {
                key = action;
                capture = Capture::Release;
                return true;
            }));
        };
        for (std::size_t action = 0; action < KeyLabels.size(); action++)
        {
            add(action, KeyLabels[action]);
        }
        auto& values = controls.GetKeyboardSettings().GetValues();
        made->Rows.push_back(MakeValueRow("foundry-input/walk_speed", KeyboardSettings::Control::WalkSpeed, Stepper(values)));
        made->Opened = [this, page = made.get(), add]
        {
            Release();
            deleteHeld = controls.GetKeys().Held(keys::Delete);
            page->Rows.erase(page->Rows.begin() + FirstModKey, page->Rows.end());
            for (const auto& binding : ModAction::GetBindings())
            {
                add(page->Rows.size(), binding.Label);
            }
        };
        return made;
    }

    bool InputMenus::KeyboardCommand(std::size_t row, MenuInput input)
    {
        const DesktopKeys& keys = controls.GetKeys();
        const bool deleted = keys.Held(keys::Delete);
        const bool clear = deleted && !deleteHeld;
        deleteHeld = deleted;
        if (capture == Capture::Idle)
        {
            controls.GetWindow().SetInputReserved(false);
            if (clear && row >= FirstModKey)
            {
                ModAction::SetKey(row - FirstModKey, 0);
                return true;
            }
            if (!clear || row >= KeyboardLayout::ActionCount)
            {
                return false;
            }
            controls.GetMapping().Clear(row);
            return true;
        }
        const KeyCode pressedKey = keys.GetPressed();
        if (capture == Capture::Listen && pressedKey != 0)
        {
            // Escape cancels.
            if (pressedKey != keys::Escape)
            {
                if (key >= FirstModKey)
                {
                    ModAction::SetKey(key - FirstModKey, pressedKey);
                }
                else
                {
                    controls.GetMapping().Change(key, pressedKey, 0);
                }
            }
            capture = Capture::Finish;
        }
        else if (input == MenuInput::Back)
        {
            capture = pressedKey != 0 ? Capture::Finish : Capture::Idle;
        }
        else if (pressedKey == 0 && capture == Capture::Release)
        {
            capture = Capture::Listen;
        }
        else if (pressedKey == 0 && capture == Capture::Finish)
        {
            capture = Capture::Idle;
        }
        controls.GetWindow().SetInputReserved(capture != Capture::Idle);
        return true;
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
        auto made = Page("GENERAL", [this]
        {
            settings.Save();
        });
        auto& values = controls.GetControllerSettings().GetValues();
        for (const auto& row : Rows)
        {
            made->Rows.push_back(MakeValueRow(row.Label, row.Value, Stepper(values)));
        }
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
        return made;
    }

    std::shared_ptr<OptionPage> InputMenus::BindingPage()
    {
        auto made = Page("foundry-input/button_bindings", [this]
        {
            Release();
            settings.Save();
        });
        made->Opened = [this, page = made.get()]
        {
            Release();
            deleteHeld = controls.GetKeys().Held(keys::Delete);
            page->Rows.erase(page->Rows.begin() + ButtonLabels.size(), page->Rows.end());
            for (const auto& binding : ModAction::GetBindings())
            {
                const auto action = static_cast<std::int32_t>(page->Rows.size());
                page->Rows.push_back(OptionRow::Custom(binding.Label, [this, action]() -> std::string
                {
                    if (button == action)
                    {
                        return "foundry-input/press_a_button";
                    }
                    const auto physical = ModAction::GetButton(action - ButtonLabels.size());
                    return physical < 0 ? "foundry-i18n/unbound" : std::string(controls.GetArtwork().Physical(physical).Label);
                }, {}, [this, action]
                {
                    button = action;
                    buttonCapture = {};
                    return true;
                }));
            }
        };
        made->Command = [this](std::size_t row, MenuInput)
        {
            return BindingCommand(row);
        };
        for (std::size_t index = 0; index < ButtonLabels.size(); index++)
        {
            const auto action = static_cast<std::int32_t>(index);
            made->Rows.push_back(OptionRow::Custom(std::string(ButtonLabels[index]), [this, action]
            {
                return button == action ? std::string("foundry-input/press_a_button") : std::string(controls.GetArtwork().Action(action).Label);
            }, {}, [this, action]
            {
                button = action;
                buttonCapture = {};
                return true;
            }));
        }
        return made;
    }

    bool InputMenus::BindingCommand(std::size_t row)
    {
        const bool deleted = controls.GetKeys().Held(keys::Delete);
        const bool clear = deleted && !deleteHeld;
        deleteHeld = deleted;
        if (clear && button < 0 && row >= ButtonLabels.size())
        {
            ModAction::SetButton(row - ButtonLabels.size(), -1);
            return true;
        }
        if (button < 0)
        {
            controls.GetWindow().SetInputReserved(false);
            return false;
        }
        if (static_cast<std::size_t>(button) < ButtonLabels.size())
        {
            controls.GetBindings().Capture(buttonCapture, button);
        }
        else if (const auto physical = controls.GetBindings().TakeButton(buttonCapture); physical >= 0)
        {
            ModAction::SetButton(button - ButtonLabels.size(), physical);
        }
        if (buttonCapture.Done)
        {
            button = -1;
        }
        controls.GetWindow().SetInputReserved(button >= 0);
        return true;
    }

    void InputMenus::Release()
    {
        capture = Capture::Idle;
        button = -1;
        controls.GetWindow().SetInputReserved(false);
    }

    void InputMenus::ResetKeyboard()
    {
        controls.GetKeyboardSettings().GetValues().Reset();
        controls.GetMapping().Reset();
        ModAction::Reset(true);
        settings.Save();
    }

    void InputMenus::ResetController()
    {
        controls.GetControllerSettings().GetValues().Reset();
        controls.GetGyro().Reset();
        controls.GetTriggerSettings().Reset();
        controls.GetBindings().Reset();
        ModAction::Reset(false);
        settings.Save();
    }
}
