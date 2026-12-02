#include "GamepadBindingScreen.hpp"
#include "../controls/Bindings.hpp"
#include "interface/prompts/ControllerArtwork.hpp"
#include <blackout/InputReservation.hpp>
#include <blackout/MenuItem.hpp>
#include <blackout/OptionScreen.hpp>
#include <blackout/OptionWidgets.hpp>

namespace input
{
    namespace
    {
        constexpr char s_ScreenID[] = "input.screen.bindings.1";
        constexpr blackout::MenuItem s_Rows[]{
            { 2, 2, 23, "BUTTON BINDINGS", "blackout-input/reload", blackout::ControlKind::PadBind, 0 },
            { 2, 2, 24, "BUTTON BINDINGS", "blackout-input/melee", blackout::ControlKind::PadBind, 1 },
            { 2, 2, 25, "BUTTON BINDINGS", "blackout-input/interact", blackout::ControlKind::PadBind, 2 },
            { 2, 2, 26, "BUTTON BINDINGS", "blackout-input/toggle_suppressor", blackout::ControlKind::PadBind, 3 },
            { 2, 2, 27, "BUTTON BINDINGS", "blackout-input/black_button", blackout::ControlKind::PadBind, 4 },
            { 2, 2, 28, "BUTTON BINDINGS", "blackout-input/next_music_track", blackout::ControlKind::PadBind, 5 },
            { 2, 2, 29, "BUTTON BINDINGS", "blackout-input/throw_grenade", blackout::ControlKind::PadBind, 6 },
            { 2, 2, 30, "BUTTON BINDINGS", "blackout-input/fire", blackout::ControlKind::PadBind, 7 },
            { 2, 2, 31, "BUTTON BINDINGS", "blackout-input/firing_mode_scope_zoom", blackout::ControlKind::PadBind, 8 },
            { 2, 2, 32, "BUTTON BINDINGS", "blackout-input/health_pack", blackout::ControlKind::PadBind, 9 },
            { 2, 2, 33, "BUTTON BINDINGS", "blackout-input/change_weapon_down", blackout::ControlKind::PadBind, 10 },
            { 2, 2, 34, "BUTTON BINDINGS", "blackout-input/change_weapon_up", blackout::ControlKind::PadBind, 11 },
            { 2, 2, 35, "BUTTON BINDINGS", "blackout-input/pause_menu", blackout::ControlKind::PadBind, 12 },
            { 2, 2, 36, "BUTTON BINDINGS", "blackout-input/objectives", blackout::ControlKind::PadBind, 13 },
            { 2, 2, 37, "BUTTON BINDINGS", "blackout-input/crouch", blackout::ControlKind::PadBind, 14 },
            { 2, 2, 38, "BUTTON BINDINGS", "blackout-input/aim", blackout::ControlKind::PadBind, 15 },
        };
    }

    GamepadBindingScreen GamepadBindingScreen::s_Instance;

    bool GamepadBindingScreen::publish(const blackout::ModAPI& api)
    {
        static constexpr blackout::OptionScreen s_Screen{ "BUTTON BINDINGS", nullptr, nullptr, std::size(s_Rows),
                                                          [](std::size_t row) -> blackout::OptionRow
        {
            return { s_Rows[row].Label, s_Instance.m_Action == s_Rows[row].Control ? "PRESS A BUTTON" : presentation::ControllerArtwork::action(s_Rows[row].Control).Label };
        },
                                                          [](std::size_t row, blackout::OptionAction action)
        {
            if (action != blackout::OptionAction::Confirm)
                return false;
            s_Instance.m_Action = s_Rows[row].Control;
            s_Instance.m_Capture = {};
            return true;
        } };
        static constexpr blackout::OptionWidgets s_Widgets{
            []
        {
            s_Instance.m_Action = -1;
        },
            []
        {
            if (s_Instance.m_Action < 0)
                return false;
            Bindings::capture(s_Instance.m_Capture, s_Instance.m_Action);
            if (s_Instance.m_Capture.Done)
                s_Instance.m_Action = -1;
            return true;
        },
            [](std::size_t row) -> const char*
        {
            return s_Instance.m_Action == s_Rows[row].Control ? nullptr : presentation::ControllerArtwork::action(s_Rows[row].Control).Icon;
        }
        };

        static constexpr blackout::InputReservation s_Reservation{ []
        {
            return s_Instance.m_Action >= 0;
        } };
        return s_Reservation.publish(api, s_ScreenID) && api.publishService(s_ScreenID, &s_Screen) && s_Widgets.publish(api, s_ScreenID);
    }
}
