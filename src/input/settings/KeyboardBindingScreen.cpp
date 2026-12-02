#include "KeyboardBindingScreen.hpp"
#include "../keyboard/KeyboardMapping.hpp"
#include "KeyboardSettings.hpp"
#include <algorithm>
#include <blackout/InputReservation.hpp>
#include <blackout/MenuItem.hpp>
#include <blackout/OptionWidgets.hpp>
#include <blackout/Preferences.hpp>
#include <blackout/ServiceRef.hpp>
#include <cctype>

namespace input
{
    namespace
    {
        constexpr char s_ScreenID[] = "input.screen.keyboard.1";
        static constexpr blackout::MenuItem s_Rows[]{
            { 1, 1, 9, "KEYBOARD", "blackout-input/move_forward", blackout::ControlKind::Bind, KeyboardLayout::indexOf("move_forward") },
            { 1, 1, 10, "KEYBOARD", "blackout-input/move_back", blackout::ControlKind::Bind, KeyboardLayout::indexOf("move_back") },
            { 1, 1, 11, "KEYBOARD", "blackout-input/strafe_left", blackout::ControlKind::Bind, KeyboardLayout::indexOf("strafe_left") },
            { 1, 1, 12, "KEYBOARD", "blackout-input/strafe_right", blackout::ControlKind::Bind, KeyboardLayout::indexOf("strafe_right") },
            { 1, 1, 13, "KEYBOARD", "blackout-input/walk", blackout::ControlKind::Bind, KeyboardLayout::indexOf("walk") },
            { 1, 1, 14, "KEYBOARD", "blackout-input/crouch", blackout::ControlKind::Bind, KeyboardLayout::indexOf("crouch") },
            { 1, 1, 15, "KEYBOARD", "blackout-input/fire", blackout::ControlKind::Bind, KeyboardLayout::indexOf("fire") },
            { 1, 1, 16, "KEYBOARD", "blackout-input/aim", blackout::ControlKind::Bind, KeyboardLayout::indexOf("aim") },
            { 1, 1, 17, "KEYBOARD", "blackout-input/melee", blackout::ControlKind::Bind, KeyboardLayout::indexOf("melee") },
            { 1, 1, 18, "KEYBOARD", "blackout-input/reload", blackout::ControlKind::Bind, KeyboardLayout::indexOf("reload") },
            { 1, 1, 19, "KEYBOARD", "blackout-input/interact", blackout::ControlKind::Bind, KeyboardLayout::indexOf("interact") },
            { 1, 1, 20, "KEYBOARD", "blackout-input/throw_grenade", blackout::ControlKind::Bind, KeyboardLayout::indexOf("grenade") },
            { 1, 1, 21, "KEYBOARD", "blackout-input/change_weapon_up", blackout::ControlKind::Bind, KeyboardLayout::indexOf("weapon_up") },
            { 1, 1, 22, "KEYBOARD", "blackout-input/change_weapon_down", blackout::ControlKind::Bind, KeyboardLayout::indexOf("weapon_down") },
            { 1, 1, 23, "KEYBOARD", "blackout-input/toggle_suppressor", blackout::ControlKind::Bind, KeyboardLayout::indexOf("suppressor") },
            { 1, 1, 24, "KEYBOARD", "blackout-input/firing_mode_scope_zoom", blackout::ControlKind::Bind, KeyboardLayout::indexOf("firing_mode") },
            { 1, 1, 25, "KEYBOARD", "blackout-input/health_pack", blackout::ControlKind::Bind, KeyboardLayout::indexOf("health_pack") },
            { 1, 1, 26, "KEYBOARD", "blackout-input/next_music_track", blackout::ControlKind::Bind, KeyboardLayout::indexOf("next_track") },
            { 1, 1, 27, "KEYBOARD", "blackout-input/objectives", blackout::ControlKind::Bind, KeyboardLayout::indexOf("back") },
            { 1, 1, 28, "KEYBOARD", "blackout-input/pause_menu", blackout::ControlKind::Bind, KeyboardLayout::indexOf("pause") },
            { 1, 1, 29, "KEYBOARD", "blackout-input/toggle_hud", blackout::ControlKind::Bind, KeyboardLayout::indexOf("hide_hud") },
            { 1, 1, 32, "KEYBOARD", "blackout-input/look_up", blackout::ControlKind::Bind, KeyboardLayout::indexOf("look_up") },
            { 1, 1, 33, "KEYBOARD", "blackout-input/look_down", blackout::ControlKind::Bind, KeyboardLayout::indexOf("look_down") },
            { 1, 1, 34, "KEYBOARD", "blackout-input/look_left", blackout::ControlKind::Bind, KeyboardLayout::indexOf("look_left") },
            { 1, 1, 35, "KEYBOARD", "blackout-input/look_right", blackout::ControlKind::Bind, KeyboardLayout::indexOf("look_right") },
            { 1, 1, 36, "KEYBOARD", "blackout-input/walk_speed", blackout::ControlKind::Value, KeyboardSettings::Control::WalkSpeed, KeyboardSettings::Service },
        };
    }

    KeyboardBindingScreen KeyboardBindingScreen::s_Instance;

    std::string KeyboardBindingScreen::label(std::size_t i)
    {
        std::string label = KeyboardMapping::operations().binding(s_Rows[i].Control);
        for (char& c : label) c = c == ',' ? '/' : char(std::toupper(static_cast<unsigned char>(c)));
        return label;
    }

    blackout::OptionRow KeyboardBindingScreen::row(std::size_t i)
    {
        const auto& item = s_Rows[i];
        if (item.Kind == blackout::ControlKind::Value)
        {
            thread_local char s_Value[32];
            KeyboardSettings::controls().value(item.Control, 0, s_Value, sizeof(s_Value));
            return { item.Label, s_Value };
        }
        auto& self = s_Instance;
        if (self.m_Capture != Capture::Idle && self.m_Capture != Capture::Finish && self.m_Action == i)
            return { item.Label, "PRESS A KEY" };
        thread_local std::string s_Text;
        s_Text = label(i);
        return { item.Label, s_Text.empty() ? "UNBOUND" : s_Text.c_str() };
    }

    const char* KeyboardBindingScreen::icon(std::size_t i)
    {
        if (s_Rows[i].Kind != blackout::ControlKind::Bind || (s_Instance.m_Capture != Capture::Idle && s_Instance.m_Action == i))
            return nullptr;
        thread_local std::string s_Icon;
        s_Icon = label(i);
        if (s_Icon.empty())
            return nullptr;
        if (auto sep = s_Icon.find('/'); sep != s_Icon.npos)
            s_Icon.resize(sep);
        s_Icon.insert(0, "K:");
        return s_Icon.c_str();
    }

    bool KeyboardBindingScreen::activate(std::size_t i, blackout::OptionAction action)
    {
        const auto& item = s_Rows[i];
        auto& self = s_Instance;
        if (item.Kind == blackout::ControlKind::Value)
        {
            char text[32];
            KeyboardSettings::controls().value(item.Control, action == blackout::OptionAction::Previous ? -1 : 1, text, sizeof(text));
            self.m_File->save();
            return true;
        }
        if (action != blackout::OptionAction::Confirm)
            return false;
        self.m_Action = i;
        self.m_Capture = Capture::Release;
        self.m_Hardware->pressed();
        return true;
    }

    blackout::RowCommandResult KeyboardBindingScreen::poll(std::size_t i, bool back)
    {
        using enum blackout::RowCommandResult;
        auto& self = s_Instance;
        bool deleted = self.m_Hardware->held(0x2e);
        bool clear = deleted && !self.m_DeleteHeld;
        self.m_DeleteHeld = deleted;
        auto& mapping = KeyboardMapping::operations();
        if (self.m_Capture == Capture::Idle)
        {
            if (!clear || s_Rows[i].Kind != blackout::ControlKind::Bind)
                return Pass;
            const auto action = s_Rows[i].Control;
            std::string before = mapping.binding(action);
            mapping.unbind(action);
            return before != mapping.binding(action) ? Changed : Consume;
        }
        int key = self.m_Hardware->pressed();
        if (self.m_Capture == Capture::Listen && key)
        {
            if (key != 0x1b)
                mapping.bind(s_Rows[self.m_Action].Control, key, 0);
            self.m_Capture = Capture::Finish;
        }
        else if (back)
            self.m_Capture = key ? Capture::Finish : Capture::Idle;
        else if (!key && self.m_Capture == Capture::Release)
            self.m_Capture = Capture::Listen;
        else if (!key && self.m_Capture == Capture::Finish)
            self.m_Capture = Capture::Idle;
        return Consume;
    }

    bool KeyboardBindingScreen::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::KeyboardHardware> hardware(api, blackout::KeyboardHardwareService);
        blackout::ServiceRef<blackout::PreferenceFile> file(api, blackout::PreferenceFileService);
        if (!hardware || !file)
            return false;
        s_Instance.m_Hardware = &*hardware;
        s_Instance.m_File = &*file;
        static constexpr blackout::OptionScreen s_Screen{ "KEYBOARD", nullptr, nullptr, std::size(s_Rows), row, activate };
        static constexpr blackout::OptionWidgets s_Widgets{ []
        {
            s_Instance.m_Capture = Capture::Idle;
            s_Instance.m_DeleteHeld = s_Instance.m_Hardware->held(0x2e);
        }, nullptr, icon };
        static constexpr blackout::OptionRowCommands s_Commands{ poll };

        static constexpr blackout::InputReservation s_Reservation{ []
        {
            return s_Instance.m_Capture != Capture::Idle;
        } };
        return s_Reservation.publish(api, s_ScreenID) && api.publishService(s_ScreenID, &s_Screen) && s_Widgets.publish(api, s_ScreenID) && s_Commands.publish(api, s_ScreenID);
    }
}
