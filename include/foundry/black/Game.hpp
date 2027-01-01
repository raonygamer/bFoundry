#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/Objective.hpp>
#include <foundry/black/Streaming.hpp>

#include <foundry/Padding.hpp>

#include <bjit/guest/Memory.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's game, its world and its clock (USA default.xbe).

namespace black
{
    using foundry::Padding;

    /// Bitmap face shared by the game's own text and Apt. See Font for the known layout.
    struct Font;
    struct GunSoundTable;

    /// The game's clock, which counts the game's steps in the frames shown.
    ///
    /// @note Its update at 0xBE3F0 takes the clock in ECX: it adds the frames since the last update at frame to
    ///       the steps, and sets Time from them in steps of RetailStep (0xBE45B to 0xBE485).
    struct GameTimer
    {
        std::uint32_t LastFrame;        ///< Frame counter sampled on the previous clock update.
        Padding<0xC - 0x4> Unknown4;    ///< Unmapped bytes before WholeSteps.
        std::uint32_t WholeSteps;       ///< Completed units of the game clock.
        std::uint32_t PartialSteps;     ///< Numerator of the next incomplete step.
        Padding<0x18 - 0x14> Unknown14; ///< Unmapped bytes before Divisor.
        /// Units per whole step.
        ///
        /// @note The clock reads this subdivision at 0xBE427.
        std::uint32_t Divisor;
        /// The seconds of a step, which the game's simulation advances by.
        float Delta;
        float Time; ///< Accumulated simulation time in seconds.

        /// Presentation counter shared by the clocks.
        ///
        /// @note The frames shown, which a clock's update compares with the last it saw (0xBE3F3).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved Frame;
        /// The seconds of a step at the console's frame rate: a thirtieth.
        FOUNDRY_API static GPointer<float>::Resolved RetailStep;

        /// Combines completed steps and the fractional remainder.
        ///
        /// @return Elapsed steps, using one as the denominator if Divisor is zero.
        double GetSteps() const
        {
            return WholeSteps + static_cast<double>(PartialSteps) / std::max(Divisor, 1u);
        }
    };

    static_assert(sizeof(GameTimer) == 0x24);
    static_assert(offsetof(GameTimer, WholeSteps) == 0xC && offsetof(GameTimer, Divisor) == 0x18);
    static_assert(offsetof(GameTimer, Delta) == 0x1C && offsetof(GameTimer, Time) == 0x20);

    /// The world of the level being played, which starts with its clock.
    struct World
    {
        GameTimer Timer;                             ///< Simulation clock local to the level.
        Padding<0x30 - sizeof(GameTimer)> Unknown24; ///< Unmapped bytes before Local.
        /// The player's character.
        Character Local;
        GPointer<Objective> Objectives;         ///< Table searched at 0x1BA710.
        std::uint32_t ObjectiveCount;           ///< Number of entries in Objectives.
        Padding<0x49D0 - 0x938> Unknown938;     ///< Remaining world objects.
        std::array<UnitSlot, 2> Slots;          ///< Alternating area buffers.
        Padding<0x10> Unknown5AD0;              ///< Streaming bookkeeping.
        std::int32_t LoadState;                 ///< 0x1EE73E marks the world ready with 0x1C.
        std::int32_t UnloadState;               ///< Starts at 0x1D and reaches 0x37 at 0x1EBFBF.
        std::uint32_t Transition;               ///< Nonzero during a unit handover.
        std::uint8_t Level;                     ///< Active disc level.
        std::uint8_t Stage;                     ///< Current stage of the mission.
        Padding<2> Unknown5AEE;                 ///< Alignment before the unit index.
        std::int32_t Unit;                      ///< Current one-based area number.
        GPointer<MissionDefinition> Definition; ///< Level metadata loaded from the disc.
        Padding<0x5B30 - 0x5AF8> Unknown5AF8;   ///< Unmapped bytes before GunSounds.
        GPointer<GunSoundTable> GunSounds;      ///< The level's StLevel.bin (0x13FD45).
        Padding<0x5CB0 - 0x5B34> Unknown5B34;   ///< Unmapped bytes before SilverWeapons.
        /// Selects the silver weapon set and BLACK's unlimited reserves.
        ///
        /// @note The loader sets this at 0x1EE1B5 and 0x1EE1D7. It becomes the high byte of the guns resource
        ///       key at 0x1EE201. The first-person loader checks it at 0x1D4F43 and firing at 0x1EFC0F.
        std::uint8_t SilverWeapons;
        /// Whether BLACK substitutes the bonus M16A2 for the mission's starting weapon.
        ///
        /// @note The loader sets this at 0x1EE1EF or clears it at 0x1EE1F8. Loadout::SetDefault reads it at
        ///       0x1B78B8. The equipment paths at 0x1DECFF and 0x1DEE54 select the same weapon key.
        std::uint8_t BonusM16A2;

        /// @return The active buffer in a ready world.
        std::size_t GetSlot() const noexcept
        {
            return (static_cast<unsigned>(Unit) + !(Definition->Flags & 1u)) % 2;
        }

        /// Checks for a resident successor of the current unit (0x1C7620).
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ESI, GPointer<World>>, InRegister<bjit::guest::Register::ECX, std::int32_t>)>::Resolved ActivateNext;
        /// Requests the next scripted unit (0x1B73B0).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<World>>, std::int32_t)>::Resolved Advance;

        /// Cell for the currently loaded world.
        ///
        /// @note Read as the world by the loader's wait at 0x1F9130; null outside a level.
        FOUNDRY_API static GPointer<GPointer<World>>::Resolved Current;
        /// Waits for the world's loader at the end of each frame; its argument is not known.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved WaitForLoader;
        /// Takes the level's load one step further, from a game state's entry once a frame.
        ///
        /// @note Switches on LoadState (0x1EDCE7) and returns true once it stores 0x1C. From 0x1C it first releases
        ///       the previous level (0x1EDCAB).
        FOUNDRY_API static GFunction<bool(GPointer<World>)>::Resolved Load;

        /// Unlinks a live entity and its spatial node, as the sector loop does at 0x1EB23B.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<World>>, InRegister<bjit::guest::Register::EDX, GPointer<void>>)>::Resolved Unlink;
        /// Takes one step toward releasing the mission. Returns true after the last step.
        FOUNDRY_API static GFunction<bool(GPointer<World>)>::Resolved Unload;

        /// Reads the resolved world cell.
        ///
        /// @return The borrowed level world, or null outside a level.
        static World* Get() noexcept
        {
            return Current->Get();
        }
    };

    static_assert(offsetof(World, Local) == 0x30 && offsetof(World, Objectives) == 0x930 && offsetof(World, ObjectiveCount) == 0x934);
    static_assert(offsetof(World, UnloadState) == 0x5AE4);
    static_assert(offsetof(World, Stage) == 0x5AED);
    static_assert(offsetof(World, SilverWeapons) == 0x5CB0 && offsetof(World, BonusM16A2) == 0x5CB1);
    static_assert(offsetof(World, Slots) == 0x49D0 && offsetof(World, LoadState) == 0x5AE0 && offsetof(World, Unit) == 0x5AF0 && offsetof(World, Definition) == 0x5AF4 && offsetof(World, GunSounds) == 0x5B30);

    /// A state the game is in, as its loop enters and updates it; past its start, each state's layout is its own,
    /// as FrontEndState's.
    struct GameState
    {
        Padding<4> Unknown0;  ///< State methods.
        std::uint32_t Step;   ///< Mission loader step at 0x20F7C.
        GPointer<void> Phase; ///< Active mission substate at 0x20F80.
        std::uint32_t Flags;  ///< Mission outcome bits set at 0x1F45C0 (failure), 0x1F45B0 (success) and 0x1F4590 (end).

        /// Sets the mission failure flag at 0x1F45C0, with the caller's argument on the stack.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<GameState>>, std::uint32_t)>::Resolved Fail;
        /// Sets the mission completion flag at 0x1F45B0.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<GameState>>, std::uint32_t)>::Resolved Complete;
    };

    static_assert(offsetof(GameState, Phase) == 8 && offsetof(GameState, Flags) == 12);

    /// The state a completed mission ends in, 0x2104C into the game: the picture and the sound fade to nothing
    /// over Length seconds, then the front end opens on the report.
    struct MissionEnding
    {
        static constexpr float Length = 3.f; ///< Seconds from entering the state (0x1FF86C) to the front end.

        Padding<8> Unknown0; ///< Unmapped bytes before End.
        /// Time on the game's clock at which the front end opens.
        float End;

        /// Shows the fade for the time left and opens the front end after End.
        ///
        /// @note The update that still has the whole Length ahead, the one entering the state, also starts the
        ///       closing screen effect.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<MissionEnding>>)>::Resolved Update;
    };

    static_assert(offsetof(MissionEnding, End) == 0x8);

    /// Current sample used by both the player controller and the front end.
    /// @note The pause edge test at 0x1F5F21 compares the current bank with the
    ///       previous one. The stick read at 0x1EC4AD indexes 28 analog values.
    struct PadReport
    {
        Padding<9> Unknown0;                   ///< Unmapped bytes before Previous.
        std::array<std::uint8_t, 28> Previous; ///< Buttons on the previous frame.
        std::array<std::uint8_t, 28> Held;     ///< Buttons down this frame.
        Padding<3> Unknown41;                  ///< Alignment before Strength.
        std::array<float, 28> Strength;        ///< Current analog levels, including stick directions.
    };

    static_assert(offsetof(PadReport, Previous) == 0x9 && offsetof(PadReport, Held) == 0x25 && offsetof(PadReport, Strength) == 0x44);

    /// One console port as the game samples it.
    ///
    /// @note PRESS START's listener steps the ports by 0x16C (0x11A76A).
    struct PadDevice
    {
        Padding<8> Unknown0;             ///< Unmapped bytes before Assigned.
        std::uint8_t Assigned;           ///< Set when the port becomes the player's (0x11A7C2).
        Padding<3> Unknown9;             ///< Unmapped bytes before Report.
        GPointer<PadReport> Report;      ///< Current button sample (0x1F5F16).
        Padding<0x16C - 0x10> Unknown10; ///< Unmapped remainder.
    };

    static_assert(sizeof(PadDevice) == 0x16C && offsetof(PadDevice, Report) == 0xC);

    /// Sampler of the console's four ports.
    struct PadSampler
    {
        Padding<0x518> Unknown0;        ///< Unmapped bytes before Ports.
        std::array<PadDevice, 4> Ports; ///< Controllers in port order (0x11A779).

        /// Guest cell holding the sampler.
        FOUNDRY_API static GPointer<GPointer<PadSampler>>::Resolved Current;
    };

    static_assert(offsetof(PadSampler, Ports) == 0x518);

    /// Root of the game's clock, active state, options and font set.
    ///
    /// @note The game, which keeps the clock the front end's films and the player's animations take their steps
    ///       from (0x17B314, 0x206180), the state it is in, which its loop (0x20F6E5) updates each frame, the
    ///       profile's options and the fonts it loads.
    struct Game
    {
        Padding<0x20120> Unknown0;                                   ///< Unmapped bytes before Timer.
        GameTimer Timer;                                             ///< Clock shared by menu films and player animations.
        Padding<0x2014C - 0x20120 - sizeof(GameTimer)> Unknown20144; ///< Unmapped bytes before Difficulty.
        /// Profile difficulty index.
        ///
        /// @note The difficulty played: easy, normal, hard or Black Ops, from 0 (0x124CF0).
        std::uint32_t Difficulty;
        Padding<0x20158 - 0x20150> Unknown20150; ///< Unmapped bytes before Brightness.
        /// The picture setup's brightness, from 0 to 1, which SetGammaLevel, its native, stores with
        /// PictureSetup::brightness and the display's.
        float Brightness;
        /// Sound Setup gains before the sound engine applies its volume curve.
        ///
        /// @note SetSfxValue at 0x11DD6B and SetMusicValue at 0x11DCD2 write these fractions.
        float SFXVolume;
        float MusicVolume; ///< Music slider gain from zero to one.
        /// Current profile's automatic saving policy.
        ///
        /// @note StartAutosaveSelect compares the requested flag to this byte at 0x11347B before confirming.
        std::uint8_t Autosave;
        Padding<0x20174 - 0x20165> Unknown20165; ///< Unmapped bytes before ButtonMap.
        /// Button index for each action of the player's controller, which Input::Map points at once assigned.
        std::array<std::uint32_t, 0x25> ButtonMap;
        Padding<0x2020C - 0x20208> Unknown20208; ///< Unmapped bytes before Level.
        /// Selected or most recently played level ID.
        ///
        /// @note The level being played, or last played, and its stage, from 1, which a mission starts at
        ///       (StartNewMission, 0x20DEF0).
        std::uint8_t Level;
        std::uint8_t Stage; ///< One-based starting stage within Level.
        /// Set by StartNewMission, not by RestartMission; what it changes is not known.
        std::uint8_t NewMission;
        Padding<0x20220 - 0x2020F> Unknown2020F; ///< Unmapped bytes before FrontEndState.
        /// The front end's state, which State points at while the game is in it.
        GameState FrontEndState;
        Padding<0x20F78 - 0x20230> Unknown20230; ///< Unmapped bytes before MissionState.
        /// Embedded state for loading and playing the mission.
        ///
        /// @note The mission's state, which loads the level and plays it (0x1241C0, 0x20DE06).
        GameState MissionState;
        Padding<0x2103C - 0x20F88> Unknown20F88;                         ///< Prior substates.
        GameState Failed;                                                ///< Failed mission substate selected by 0x20EB60.
        MissionEnding Ending;                                            ///< Completion fade selected by 0x20EB60.
        Padding<0x21060 - 0x2104C - sizeof(MissionEnding)> Unknown21058; ///< Unmapped bytes before Pad.
        /// Controller read for the player, null until PRESS START assigns one (0x11A7BC).
        GPointer<PadDevice> Pad;
        Padding<0x21070 - 0x21064> Unknown21064; ///< Unmapped bytes before State.
        /// Active state updated by the loop.
        ///
        /// @note The state the game is in, which entering the next (0x20D3B7) changes.
        GPointer<void> State;
        GPointer<void> Next;     ///< Next game state queued at 0x20DCA0.
        Padding<4> Unknown21078; ///< Unmapped bytes before Fonts.
        /// Loaded bitmap faces available to Apt.
        ///
        /// @note The fonts it loads, of which the font lookup at 0x13CD0 searches both.
        std::array<GPointer<const Font>, 2> Fonts;
        Padding<4> Unknown21084;                 ///< State transition bookkeeping.
        std::uint32_t PauseRequest;              ///< One pauses, two resumes (0x20D44B and 0x20D569).
        std::uint32_t StallRequest;              ///< Wait for a streaming buffer at 0x20D66C.
        std::uint32_t FreezeEffects;             ///< A value of one freezes the spark camera history at USA 0x16D915.
        Padding<4> Unknown21094;                 ///< Unmapped bytes before Sequence.
        std::uint32_t Sequence;                  ///< Scripted death sets one at 0x2002C0.
        Padding<0x210C8 - 0x2109C> Unknown2109C; ///< Unmapped bytes before Paused.
        std::uint8_t Paused;                     ///< World paused.
        std::uint8_t Stalled;                    ///< Streaming wait active at 0x1F10E5.
        Padding<1> Unknown210CA;                 ///< Unmapped byte before ShowPause.
        std::uint8_t ShowPause;                  ///< Whether the requested pause opens the menu (0x1BD37F).

        /// Guest cell holding the active game object.
        ///
        /// @note Read as the game by its loop (0x20F6E5) and its clock's users (0x17B314, 0x206180).
        FOUNDRY_API static GPointer<GPointer<Game>>::Resolved Current;
        /// Returns the requested movie font with the first face as fallback.
        ///
        /// @note (game, name): the game's font a movie's font named name is drawn in, as Apt's text asks for it:
        ///       "ITC Machine Std" the first, "Eurostile LT Std" the second (the names at 0x29D998), and the
        ///       first for any other.
        FOUNDRY_API static GFunction<GPointer<Font>(GPointer<Game>, GPointer<const char>)>::Resolved FontNamed;

        /// Resumes the simulation after the pending unit becomes available.
        ///
        /// @note 0x1BE8F0 takes no arguments and sets StallRequest to two only if Stalled is set.
        FOUNDRY_API static GFunction<void()>::Resolved ResumeStreaming;

        /// Reads the resolved game cell.
        ///
        /// @return The borrowed game object, or null before creation.
        static Game* Get() noexcept
        {
            return Current->Get();
        }

        /// Compares the active state with the embedded menu state.
        ///
        /// @return True if the loop is running the front end.
        bool IsInFrontEnd() const noexcept
        {
            return State.GetAddress() == bjit::guest::ToAddress(&FrontEndState);
        }

        /// Compares the active state with the embedded mission state.
        ///
        /// @return True during the mission state, including level loading.
        bool IsInMission() const noexcept
        {
            return State.GetAddress() == bjit::guest::ToAddress(&MissionState);
        }
    };

    static_assert(offsetof(Game, Failed) == 0x2103C && offsetof(Game, Ending) == 0x2104C);
    static_assert(offsetof(Game, PauseRequest) == 0x21088 && offsetof(Game, StallRequest) == 0x2108C && offsetof(Game, FreezeEffects) == 0x21090 && offsetof(Game, Sequence) == 0x21098);
    static_assert(offsetof(Game, Paused) == 0x210C8 && offsetof(Game, ShowPause) == 0x210CB);
    static_assert(offsetof(Game, Timer) + offsetof(GameTimer, Delta) == 0x2013C);
    static_assert(offsetof(Game, SFXVolume) == 0x2015C && offsetof(Game, MusicVolume) == 0x20160);
    static_assert(offsetof(Game, Autosave) == 0x20164);
    static_assert(offsetof(Game, ButtonMap) == 0x20174 && offsetof(Game, Pad) == 0x21060);
    static_assert(offsetof(Game, Brightness) == 0x20158 && offsetof(Game, Fonts) == 0x2107C && offsetof(Game, Difficulty) == 0x2014C && offsetof(Game, Level) == 0x2020C && offsetof(Game, NewMission) == 0x2020E && offsetof(Game, FrontEndState) == 0x20220 && offsetof(Game, MissionState) == 0x20F78 && offsetof(Game, State) == 0x21070);
}
