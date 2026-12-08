#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <bjit/Memory.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// BLACK's game, its world and its clock (USA default.xbe).
namespace black
{
    using foundry::Padding;

    struct WeaponInstance;

    // A font the game loads, which its text and Apt's draw in; its layout is not known.
    struct Font;

    // The game's clock, which counts the game's steps in the frames shown. Its update at
    // 0xBE3F0 takes the clock in ECX: it adds the frames since the last update at frame to
    // the steps, and sets Time from them in steps of retailStep (0xBE45B to 0xBE485).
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

        // The frames shown, which a clock's update compares with the last it saw (0xBE3F3).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved frame;
        // The seconds of a step at the console's frame rate: a thirtieth.
        FOUNDRY_API static GPointer<float>::Resolved retailStep;

        double steps() const
        {
            return WholeSteps + static_cast<double>(PartialSteps) / std::max(Divisor, 1u);
        }
    };

    static_assert(sizeof(GameTimer) == 0x24);
    static_assert(offsetof(GameTimer, WholeSteps) == 0xC && offsetof(GameTimer, Divisor) == 0x18);
    static_assert(offsetof(GameTimer, Delta) == 0x1C && offsetof(GameTimer, Time) == 0x20);

    struct Player
    {
        Padding<0x29C> Unknown0;
        GPointer<WeaponInstance> Weapon;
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

        // Read as the world by the loader's wait at 0x1F9130; null outside a level.
        FOUNDRY_API static GPointer<GPointer<World>>::Resolved current;
        // Waits for the world's loader at the end of each frame; its argument is not known.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved waitForLoader;

        static World* get() noexcept
        {
            return current->get();
        }
    };

    static_assert(offsetof(World, Local) == 0x30);

    // A state the game is in, as its loop enters and updates it; past its start, each
    // state's layout is its own, as FrontEndState's.
    struct GameState
    {
        Padding<0x10> Unknown0;
    };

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
        // stores with PictureSetup::brightness and the display's.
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
        GameState FrontEndState;
        Padding<0x20F78 - 0x20230> Unknown20230;
        // The mission's state, which loads the level and plays it (0x1241C0, 0x20DE06).
        GameState MissionState;
        Padding<0x21070 - 0x20F88> Unknown20F88;
        // The state the game is in, which entering the next (0x20D3B7) changes.
        GPointer<void> State;
        Padding<0x2107C - 0x21074> Unknown21074;
        // The fonts it loads, of which the font lookup at 0x13CD0 searches both.
        std::array<GPointer<const Font>, 2> Fonts;

        // Read as the game by its loop (0x20F6E5) and its clock's users (0x17B314,
        // 0x206180).
        FOUNDRY_API static GPointer<GPointer<Game>>::Resolved current;
        // (game, name): the game's font a movie's font named name is drawn in, as Apt's text
        // asks for it: "ITC Machine Std" the first, "Eurostile LT Std" the second (the names
        // at 0x29D998), and the first for any other.
        FOUNDRY_API static GFunction<GPointer<Font>(GPointer<Game>, GPointer<const char>)>::Resolved fontNamed;

        static Game* get() noexcept
        {
            return current->get();
        }

        bool inFrontEnd() const noexcept
        {
            return State.address() == bjit::toAddress(&FrontEndState);
        }

        bool inMission() const noexcept
        {
            return State.address() == bjit::toAddress(&MissionState);
        }
    };

    static_assert(offsetof(Game, Timer) + offsetof(GameTimer, Delta) == 0x2013C);
    static_assert(offsetof(Game, Brightness) == 0x20158 && offsetof(Game, Fonts) == 0x2107C && offsetof(Game, Difficulty) == 0x2014C && offsetof(Game, Level) == 0x2020C && offsetof(Game, NewMission) == 0x2020E && offsetof(Game, FrontEndState) == 0x20220 && offsetof(Game, MissionState) == 0x20F78 && offsetof(Game, State) == 0x21070);
}
