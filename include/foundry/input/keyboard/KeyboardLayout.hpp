#pragma once

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string_view>

namespace foundry::input
{
    /// What a key does: its name in the settings, the keys bound to it unless they say otherwise,
    /// comma-separated, and the console's controller's input it stands for.
    struct KeyboardAction
    {
        std::string_view ID;       ///< Stable setting key in the keys section.
        std::string_view Defaults; ///< Comma-separated names used without a saved binding.
        std::int32_t Button;       ///< Console action or special runtime action to simulate.
    };

    /// Static action vocabulary in keyboard menu order.
    struct KeyboardLayout
    {
        /// Handled by the runtime rather than the game, and never by the mouse.
        static constexpr std::int32_t RuntimeKey = -2;
        /// The left stick held part way while held.
        static constexpr std::int32_t Walk = -3;
        static constexpr std::int32_t Pause = 12; ///< Start button index handled specially when a menu opens.
        /// 0 to 7 are the controller's analog buttons, 8 to 15 its digital ones by bit, 16 to 19 the left stick
        /// forward, back, left and right, and 20 to 23 the right stick up, down, left and right.
        static constexpr std::int32_t Move = 16;
        static constexpr std::int32_t Look = 20; ///< First right-stick direction, followed by down, left and right.

        /// Default mappings shared by the settings reader and menu.
        static constexpr KeyboardAction Actions[] = {
            { "move_forward", "W", Move },
            { "move_back", "S", Move + 1 },
            { "strafe_left", "A", Move + 2 },
            { "strafe_right", "D", Move + 3 },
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
            { "pause", "Escape", Pause },
            { "hide_hud", "", RuntimeKey },
            { "look_up", "Up", Look },
            { "look_down", "Down", Look + 1 },
            { "look_left", "Left", Look + 2 },
            { "look_right", "Right", Look + 3 },
        };

        static constexpr std::size_t ActionCount = std::size(Actions); ///< Number of configurable desktop actions.

        /// Resolves a known action during constant evaluation.
        ///
        /// @param id Exact setting key.
        /// @return Zero-based action index. An unknown name fails constant evaluation.
        static consteval std::size_t IndexOf(std::string_view id)
        {
            for (std::size_t i = 0; i < ActionCount; i++)
            {
                if (Actions[i].ID == id)
                {
                    return i;
                }
            }
            throw "no such keyboard action";
        }
    };
}
