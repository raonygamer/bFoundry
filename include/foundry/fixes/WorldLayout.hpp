#pragma once

#include <foundry/black/Black.hpp>

#include <bjit/Memory.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/Padding.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// BLACK's world and its clock (USA default.xbe), as far as the fixes use them.
namespace foundry::ui
{
    struct Font;
}

namespace foundry::fixes::layout
{
    using bjit::Address;

    struct WeaponInstance;

    // The game's clock, which counts the game's steps in the frames shown. Its update at
    // 0xBE3F0 takes the clock in ECX: it adds the frames since the last update at
    // black::GameTimer::frame to the steps, and sets Time from them in steps of
    // black::GameTimer::retailStep (0xBE45B to 0xBE485).
    struct GameTimer
    {
        std::uint32_t LastFrame;
        Padding<0xC - 0x4> Unknown4;
        std::uint32_t WholeSteps;
        std::uint32_t PartialSteps;
        Padding<0x18 - 0x14> Unknown14;
        // The steps a frame is divided in (0xBE427).
        std::uint32_t Divisor;
        // The seconds of a step, which the game's simulation advances by.
        float Delta;
        float Time;

        double steps() const
        {
            return WholeSteps + static_cast<double>(PartialSteps) / std::max(Divisor, 1u);
        }
    };

    static_assert(offsetof(GameTimer, WholeSteps) == 0xC && offsetof(GameTimer, Divisor) == 0x18);
    static_assert(offsetof(GameTimer, Delta) == 0x1C && offsetof(GameTimer, Time) == 0x20);

    struct Player
    {
        Padding<0x29C> Unknown0;
        bjit::Pointer32<WeaponInstance> Weapon;
        Padding<0x2A4 - 0x2A0> Unknown2A0;
        // The view's magnification, which the zoom's update at 0x1BB2BA steps toward the
        // weapon's.
        float Zoom;
        Padding<0x32C - 0x2A8> Unknown2A8;
        // Set while the player asks to fire.
        std::uint32_t FireRequest;
    };

    static_assert(offsetof(Player, Weapon) == 0x29C && offsetof(Player, Zoom) == 0x2A4 && offsetof(Player, FireRequest) == 0x32C);

    // The world of the level being played, which starts with its clock.
    struct World
    {
        GameTimer Timer;
        Padding<0x30 - sizeof(GameTimer)> Unknown24;
        Player Local;

        static World* get()
        {
            return black::World::current->get();
        }
    };

    static_assert(sizeof(GameTimer) == 0x24 && offsetof(World, Local) == 0x30);

    // The game, which keeps the clock the front end's films and the player's animations
    // take their steps from (0x17B314, 0x206180), the state it is in, which its loop
    // (0x20F6E5) updates each frame, the profile's options and the fonts it loads.
    struct Game
    {
        Padding<0x20120> Unknown0;
        GameTimer Timer;
        Padding<0x2014C - 0x20120 - sizeof(GameTimer)> Unknown20144;
        // The difficulty played: easy, normal, hard or Black Ops, from 0 (0x124CF0).
        std::uint32_t Difficulty;
        Padding<0x20158 - 0x20150> Unknown20150;
        // The picture setup's brightness, from 0 to 1, which SetGammaLevel, its native,
        // stores with black::PictureSetup::brightness and the display's.
        float Brightness;
        Padding<0x2020C - 0x2015C> Unknown2015C;
        // The level being played, or last played, and its stage, from 1, which a mission
        // starts at (StartNewMission, 0x20DEF0).
        std::uint8_t Level;
        std::uint8_t Stage;
        // Set by StartNewMission, not by RestartMission; what it changes is not known.
        std::uint8_t NewMission;
        Padding<0x20220 - 0x2020F> Unknown2020F;
        // The front end's state, which State points at while the game is in it.
        Padding<0x10> FrontEndState;
        Padding<0x20F78 - 0x20230> Unknown20230;
        // The mission's state, which loads the level and plays it (0x1241C0, 0x20DE06).
        Padding<0x10> MissionState;
        Padding<0x21070 - 0x20F88> Unknown20F88;
        // The state the game is in, which entering the next (0x20D3B7) changes.
        Address State;
        Padding<0x2107C - 0x21074> Unknown21074;
        // The fonts it loads, of which the font lookup at 0x13CD0 searches both.
        std::array<GPointer<const ui::Font>, 2> Fonts;

        static Game* get()
        {
            return black::Game::current->get();
        }

        bool inFrontEnd() const noexcept
        {
            return State == bjit::toAddress(&FrontEndState);
        }

        bool inMission() const noexcept
        {
            return State == bjit::toAddress(&MissionState);
        }
    };

    static_assert(offsetof(Game, Timer) + offsetof(GameTimer, Delta) == 0x2013C);
    static_assert(offsetof(Game, Brightness) == 0x20158 && offsetof(Game, Fonts) == 0x2107C && offsetof(Game, Difficulty) == 0x2014C && offsetof(Game, Level) == 0x2020C && offsetof(Game, NewMission) == 0x2020E && offsetof(Game, FrontEndState) == 0x20220 && offsetof(Game, MissionState) == 0x20F78 && offsetof(Game, State) == 0x21070);
}
