#pragma once
#include <iterator>
#include <string_view>

namespace input
{
    struct KeyboardAction
    {
        const char* ID;
        const char* Defaults;
        int Button;
    };

    struct KeyboardLayout
    {
        static constexpr int HostKey = -2, Walk = -3;
        // 0–15 are guest buttons, 16–19 movement directions, and 20–23 look directions.
        static constexpr KeyboardAction Actions[]{
            { "move_forward", "W", 16 },
            { "move_back", "S", 17 },
            { "strafe_left", "A", 18 },
            { "strafe_right", "D", 19 },
            { "walk", "Alt", Walk },
            { "crouch", "C", 14 },
            { "fire", "LMB", 7 },
            { "aim", "RMB", 15 },
            { "melee", "V", 1 },
            { "reload", "R", 0 },
            { "interact", "F", 2 },
            { "grenade", "G", 6 },
            { "weapon_up", "E,Wheel Up", 11 },
            { "weapon_down", "Q,Wheel Down", 10 },
            { "suppressor", "T", 3 },
            { "firing_mode", "X", 8 },
            { "health_pack", "H", 9 },
            { "next_track", "N", 5 },
            { "back", "Tab", 13 },
            { "pause", "Escape", 12 },
            { "hide_hud", "", HostKey },
            { "look_up", "Up", 20 },
            { "look_down", "Down", 21 },
            { "look_left", "Left", 22 },
            { "look_right", "Right", 23 },
        };

        static consteval std::size_t indexOf(std::string_view id)
        {
            for (std::size_t i = 0; i < std::size(Actions); ++i)
                if (Actions[i].ID == id)
                    return i;
            throw "Unknown keyboard action";
        }
    };
}
