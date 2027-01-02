#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Container.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/SoundQueue.hpp>

#include <foundry/Padding.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

/// @file
/// BLACK's front end, its films and its sounds (USA default.xbe).

namespace black
{
    /// Player used for named menu sounds.
    ///
    /// @note The bank loader at 0x141BB0 stores the bank at 0x141D30 and its channel mode at 0x141D50.
    ///       FEAudio.awd requests paired channels (0x14D11D), PAudio.awd single voices (0x156763).
    struct SoundPlayer
    {
        Padding<0x24C> Unknown0; ///< Unmapped bytes before the active sound bank.
        GPointer<void> Bank;     ///< Bank searched for the requested name by 0x148A30 and 0x148C0D.
        Padding<4> Unknown250;   ///< Unmapped bytes before the channel mode.
        std::uint8_t Paired;     ///< Nonzero for the title's left and right pairs, zero for pause sounds.
    };

    static_assert(offsetof(SoundPlayer, Bank) == 0x24C && offsetof(SoundPlayer, Paired) == 0x254);

    /// The player of what passes the listener. See Sound.hpp for the known layout.
    struct PassBySound;

    /// Positional stage sounds. See Sound.hpp for the known layout.
    struct AmbientPlayer;

    /// The sound memory the waves play from. See Sound.hpp for the known layout.
    struct SoundArena;

    /// The game's sound players, and the sounds set up for what the game is doing.
    ///
    /// @note What the game's sound players are reached through from the sound system (0x11A623): the impact
    ///       player at +0x10 (0x146B30), the pass-by player at +0x1C (0x168FC1), the explosion player at +0x24
    ///       (0x1768DA) and the front end's at +0x38.
    struct SoundOutput
    {
        /// The mode the level's load configures (0x1EDFE6), whose blocks the level's definition sizes (0x13EF79).
        /// The others, 1 (0x20F50D) and 2 (0x20CAE6), take the whole level partition as one block (0x13EF60).
        static constexpr std::uint32_t Mission = 0;

        Padding<0x18> Unknown0;           ///< Other sound players.
        GPointer<FoleyPlayer> Foley;      ///< Animation sounds shared by the characters (0x14D67D).
        GPointer<PassBySound> PassBy;     ///< The player of what passes the listener.
        GPointer<AmbientPlayer> Ambience; ///< Stage sounds registered at 0x1E1DA8 and cleared at 0x1EB392.
        Padding<0x38 - 0x24> Unknown24;   ///< Unmapped bytes before Player.
        GPointer<SoundPlayer> Player;     ///< Target for the front end's sound requests.
        Padding<0x40 - 0x3C> Unknown3C;   ///< Unmapped bytes before Setup.
        /// The sounds set up for the mode last configured, one of the setups at +0x44 by mode; null once the
        /// level's release has rewound the level partition (0x1441CC).
        GPointer<void> Setup;

        /// Sets up the sounds of a mode: reserves its blocks in the level partition, unless Setup is already the
        /// mode's, and starts the setup.
        ///
        /// @note (mode in ECX, output): ret 4. For a new setup, rewinds the level partition unless the level's
        ///       release did (0x13F009) and takes the mode's ten blocks from its start (0x13F034), which the table
        ///       at 0x2AB618 records. Returns what the setup's first virtual method returns (0x13F07C).
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ECX, std::uint32_t>, GPointer<SoundOutput>)>::Resolved Configure;
    };

    static_assert(offsetof(SoundOutput, Foley) == 0x18 && offsetof(SoundOutput, Ambience) == 0x20);
    static_assert(offsetof(SoundOutput, PassBy) == 0x1C && offsetof(SoundOutput, Player) == 0x38 && offsetof(SoundOutput, Setup) == 0x40);

    /// Root of the game's sound output chain.
    ///
    /// @note The sound system, which FrontEnd::PlaySound finds the sound player through without checking that it
    ///       is there (0x11A610 to 0x11A623).
    struct SoundSystem
    {
        Padding<0xB308> Unknown0;             ///< Sound system state before the world queue.
        SoundQueue Effects;                   ///< One-shot queue used for character sounds at 0x14D8D8.
        Padding<0xD3A0 - 0xD378> UnknownD378; ///< Unmapped bytes before Device.
        /// The device its waves are made on, which BLACK's waves at addresses of their own pass to Wave::Create
        /// (0x1413D9, 0x141B3E).
        GPointer<void> Device;
        Padding<0xD3C4 - 0xD3A4> UnknownD3A4; ///< Unmapped bytes before Streams.
        /// The streams SoundStreams::Service works on, which the game passes it once a frame (0x150603).
        GPointer<SoundStreams> Streams;
        GPointer<SoundOutput> Output;         ///< Link to the current player, empty before sound startup.
        Padding<0xD3E4 - 0xD3CC> UnknownD3CC; ///< Unmapped bytes before Arena.
        GPointer<SoundArena> Arena;           ///< The sound memory its waves play from (0x13EF60).

        /// Null until the game makes it.
        FOUNDRY_API static GPointer<GPointer<SoundSystem>>::Resolved Current;

        /// Reads the resolved sound system cell.
        ///
        /// @return The game's sound system, or null before startup.
        static SoundSystem* Get() noexcept
        {
            return Current ? Current->Get() : nullptr;
        }

        /// Checks the links which PlaySound assumes are present.
        ///
        /// @return True if the output has a player with a loaded bank.
        bool IsPlayable() const noexcept
        {
            return Output && Output->Player && Output->Player->Bank;
        }
    };

    static_assert(offsetof(SoundSystem, Effects) == 0xB308);
    static_assert(offsetof(SoundSystem, Device) == 0xD3A0 && offsetof(SoundSystem, Streams) == 0xD3C4 && offsetof(SoundSystem, Output) == 0xD3C8 && offsetof(SoundSystem, Arena) == 0xD3E4);

    /// Decoder clock of a playing film.
    ///
    /// @note A playing film's decoder, which shows a frame each FrameLength of its clock and steps the clock by
    ///       ClockStep each update (0x206180). Both are the game's when the film starts.
    struct FilmMovie
    {
        Padding<0x54> Unknown0; ///< Unmapped bytes before FrameLength.
        float FrameLength;      ///< Seconds between displayed film frames.
        float FrameTimestamp;   ///< Time of a frame on the decoder clock.
        float ClockStep;        ///< Seconds added to the decoder clock per update.
    };

    static_assert(offsetof(FilmMovie, FrameLength) == 0x54 && offsetof(FilmMovie, ClockStep) == 0x5C);

    /// The player of the front end's films: the logos, the attract loop, the menus' backgrounds and the
    /// cinematics between missions.
    struct FilmPlayer
    {
        /// The playing film's decoder, if any.
        GPointer<FilmMovie> Movie;
        Padding<0x84 - 0x4> Unknown4; ///< Unmapped bytes before Name.
        /// File name stored in the player.
        ///
        /// @note The film's file name, which 0x1F3640 copies in.
        char Name[8];
        Padding<0x1A8 - 0x8C> Unknown8C; ///< Unmapped bytes before State.
        /// Progress through film playback and shutdown.
        ///
        /// @note From 2 to 0x1C while a film plays (0x209D40, 0x1F3600); 0x37 once it is done. From 4 on, its
        ///       decoder runs.
        std::uint32_t State;
        Padding<0x1B9 - 0x1AC> Unknown1AC; ///< Unmapped bytes before Skip.
        /// Requests the end of the current film.
        ///
        /// @note Ends the playing film, as a press does (0x1F3688).
        std::uint8_t Skip;
    };

    static_assert(offsetof(FilmPlayer, Name) == 0x84);
    static_assert(offsetof(FilmPlayer, State) == 0x1A8);
    static_assert(offsetof(FilmPlayer, Skip) == 0x1B9);

    /// Region and language naming pattern and playback settings for a film.
    ///
    /// @note An entry of the film table (FrontEnd::films, read by the state's update from 0x20EE3F): the format
    ///       of its file name, as "LO_%s_%s" for the logos, filled with the region's letter and the language's
    ///       (0x20EE72), what the update starts it with (0x20EE91), and whether the film is a menu's looping
    ///       background (0x20EF19).
    struct FilmEntry
    {
        GPointer<const char> NameFormat; ///< File name pattern filled with region and language.
        std::uint32_t Index;             ///< Number passed when starting the film.
        std::uint8_t Background;         ///< Whether to loop the film behind a menu.
        Padding<3> Unknown9;             ///< Unmapped bytes to the end of FilmEntry.
    };

    static_assert(sizeof(FilmEntry) == 12);

    /// Press delivered to the current page.
    ///
    /// @note What the player pressed, as the front end's input read at 0x118B70 leaves it for its pages.
    enum class MenuInput : std::uint32_t
    {
        None = 0,    ///< No unconsumed press.
        Up = 1,      ///< Move to the preceding item vertically.
        Down = 2,    ///< Move to the following item vertically.
        Left = 3,    ///< Move or adjust toward the left.
        Right = 4,   ///< Move or adjust toward the right.
        Confirm = 5, ///< Accept the current choice.
        Back = 6,    ///< Return to the previous page.
    };

    /// Game state that runs menus, page groups and background films.
    ///
    /// @note The front end's state, the game state its menus run in, at Game + 0x20220 (vtable 0x295314): it
    ///       plays the front end's films. Its enter registers the natives that start the game and enters each of
    ///       its page groups; see docs/apt.md.
    struct FrontEndState
    {
        Padding<0x4C> Unknown0; ///< Unmapped bytes before Films.
        /// Player embedded in the front-end state.
        ///
        /// @note Updated by the state's update at 0x20F0DE, as this + 0x4C, which then reads its state
        ///       (0x20F0E6); StartVideo (0x1F8C34) passes it as Game + 0x2026C.
        FilmPlayer Films;
        /// Last film started, compared against Film to detect changes.
        ///
        /// @note The film the update last started, which it starts Film in place of where they differ (0x20ED20):
        ///       0 stops the one playing.
        std::uint32_t StartedFilm;
        /// Requested index into FrontEnd::Films.
        ///
        /// @note The film playing: an index into FrontEnd::films, which StartVideoPage writes as Game + 0x2042C
        ///       (0x1F8DE8) and the state's update reads (0x20ED1A).
        std::uint32_t Film;
        /// Enables looping through the FELoopFmv binding.
        ///
        /// @note Whether the film loops, FELoopFmv, which the state's enter binds (0x20F3E6).
        std::uint32_t LoopFilm;
        Padding<4> Unknown214; ///< Unmapped bytes before the credits.
        /// The campaign credits scroll over a sequence of background films.
        /// @note Enabled at 0x208A1E and tested by the credits update at 0x208549.
        std::uint8_t CreditsActive;
        Padding<7> Unknown219; ///< Alignment and credits start time.
        /// Completion of the scroll, independent of any one background film.
        /// @note Set at 0x20859F. The front end emits FmvHasFinished at 0x20F132
        ///       and the film callback at 0x1F8CB5 returns to the requested page.
        std::uint8_t CreditsFinished;

        FOUNDRY_API static GPointer<void>::Resolved Enter;  ///< Registers the native calls and enters each page group.
        FOUNDRY_API static GPointer<void>::Resolved Update; ///< Advances the player and the active page groups.
        FOUNDRY_API static GPointer<void>::Resolved Leave;  ///< Exits the front-end game state.

        /// Locates the embedded state even when another state is active.
        ///
        /// @return The state borrowed from Game, or null before the game exists.
        static FrontEndState* Get() noexcept
        {
            Game* const game = Game::Get();
            return game ? bjit::guest::ToPointer<FrontEndState>(bjit::guest::ToAddress(&game->FrontEndState)) : nullptr;
        }
    };

    static_assert(offsetof(FrontEndState, Films) == 0x4C);
    static_assert(offsetof(FrontEndState, CreditsActive) == 0x218 && offsetof(FrontEndState, CreditsFinished) == 0x220);
    static_assert(offsetof(FrontEndState, Films) + offsetof(FilmPlayer, State) == 0x1F4);
    static_assert(offsetof(FrontEndState, StartedFilm) == 0x208 && offsetof(FrontEndState, Film) == 0x20C && offsetof(FrontEndState, LoopFilm) == 0x210);

    /// One registered script call.
    ///
    /// @note A native a page's script can call: the hash of its name, as NameHash makes it, and the function,
    ///       which takes the call's parameters (0x112F85). Empty where Hash is 0.
    struct NativeEntry
    {
        std::uint32_t Hash;                             ///< NameHash of the native name, zero when unused.
        GFunction<void(GPointer<const char>)> Function; ///< Guest entry point taking the page's parameters.
    };

    static_assert(sizeof(NativeEntry) == 8);

    /// Value shared by game code and a script.
    ///
    /// @note A value a page's script reads and writes by name, through Apt's extern variable callbacks
    ///       (GetExternVariable 0x11EC50, SetExternVariable 0x114050), bound by a page group
    ///       (FrontEnd::BindVariable and its kin, 0x1146A0 and 0x114560).
    struct ExternVariable
    {
        /// Interpretation of the storage at Value.
        enum class Kind : std::uint32_t
        {
            None = 0,    ///< No value type assigned.
            Integer = 1, ///< Integer storage in the binding owner.
            Float = 2,   ///< Floating-point storage in the binding owner.
            /// Wide string supplied by the game.
            ///
            /// @note A text field prefixed by `&` reads a UTF-16 pointer from Strings (0x1145B0, 0x1185B6).
            WideText = 4,
            /// Narrow text in a 32-character buffer.
            ///
            /// @note The setter writes at most 31 characters (0x1141AE).
            Text = 5,
        };

        Kind Type; ///< Kind of storage supplied by the page group.
        /// The bound value, in the group that bound it.
        GPointer<void> Value;
        /// The name's hash; 0xFFFFFFFF where the entry is free.
        std::uint32_t Hash;
        /// How many bindings share it.
        std::uint32_t Bindings;
        /// Running total of reads and writes.
        ///
        /// @note Counted up by each read and write (0x17F2C, 0x11411E).
        std::uint32_t Accesses;
    };

    static_assert(sizeof(ExternVariable) == 0x14);

    /// Fixed set of name bindings for one namespace.
    ///
    /// @note Three tables serve extern callbacks at 0x17F00 and a fourth holds Strings.
    struct ExternTable
    {
        static constexpr std::size_t Capacity = 0x70; ///< Maximum simultaneous entries in one table.
        Padding<4> Unknown0;                          ///< Unmapped bytes before Entries.
        std::array<ExternVariable, Capacity> Entries; ///< Occupied and free bindings, identified by Hash.
    };

    static_assert(sizeof(ExternTable) == 0x8C4);

    /// The front end: the Flash page its menus show, the natives and variables the page's scripts reach, and the
    /// press it hands the page.
    struct FrontEnd
    {
        /// PageState of a page that runs: loaded, and not in a transition.
        static constexpr std::uint32_t RunningPage = 2;
        /// Leaving while the page's movie plays out to its last frame.
        static constexpr std::uint32_t PlayingOut = 2;
        static constexpr std::size_t NativeCount = 0x6E;  ///< Slots available to the page groups for native calls.
        static constexpr std::size_t ParameterCount = 3;  ///< Text arguments in a pending call.
        static constexpr std::size_t ContainerCount = 13; ///< Slots for movie containers searched by FindMovie.
        /// Includes slot zero and the Mag background selected at USA 0x20EE1E.
        static constexpr std::uint32_t FilmCount = 27;

        /// Selects a table by the prefix of a script name.
        ///
        /// @note The tables the variable callbacks pick by the name's prefix: "HUD" names, hashed without it,
        ///       "FE" names, and the others (0x11EC50); and the strings text fields show by '&' and the name,
        ///       hashed without it, which a page's text looks up as it is made (0x118574).
        enum class VariableTable : std::uint32_t
        {
            Other = 0,    ///< Names without a recognized prefix.
            HUD = 1,      ///< HUD bindings, hashed after stripping the prefix.
            FrontEnd = 2, ///< Names beginning with FE.
            Strings = 3,  ///< Text fields with a leading ampersand, hashed without it.
        };

        /// Menu cues numbered as in FEAudio.awd. PlayCue resolves their equivalents in the active bank.
        enum class Sound : std::uint32_t
        {
            Start = 1,    ///< Start prompt sound.
            ScBack = 2,   ///< Alternate back cue in FEAudio.awd.
            Confirm = 3,  ///< Confirmation cue.
            Back = 4,     ///< Cue for returning to the previous page.
            Collapse = 5, ///< Sound of closing a panel.
            Expand = 6,   ///< Sound of opening a panel.
            Cancel = 7,   ///< Cue for cancelling or refusing a selection.
            Proceed = 8,  ///< Cue for accepting an action.
            Map = 9,      ///< Map navigation cue.
            Scroll = 10,  ///< Cue for moving between choices.
        };

        Padding<4> Unknown0; ///< Unmapped bytes before Natives.
        /// Functions registered by the active page groups.
        ///
        /// @note Filled by RegisterNative (0x112FC0), each page group's enter.
        std::array<NativeEntry, NativeCount> Natives;
        /// Requests dispatch of FunctionName on the next update.
        ///
        /// @note FEFunctionTrigger: 1 while a call a page's script made waits for the front end's update
        ///       (0x12465C), which runs the native named FunctionName with the parameters and clears it
        ///       (0x112F30). The virtual keyboard's UpdateString is one.
        std::uint32_t CallPending;
        /// FEFunctionName.
        char FunctionName[32];
        /// FEFunctionParam1 to 3, each 60 characters, of which the setter writes at most 31.
        std::array<std::array<char, 60>, ParameterCount> Parameters;
        /// Press waiting to be delivered to the page.
        ///
        /// @note This frame's press, which the update at 0x124330 reads into the page after the input read; None
        ///       once taken.
        MenuInput Input;
        /// Nonzero while a page waits for a press to start, as the title screen does.
        std::uint32_t WaitingForStart;
        std::uint8_t InputEnabled; ///< Whether the front end permits input.
        /// Set while a press is held off, as between pages.
        std::uint8_t InputHeldOff;
        Padding<0x13A8 - 0x456> Unknown456; ///< Unmapped bytes before Variables.
        /// Bindings grouped by VariableTable.
        ///
        /// @note By VariableTable (0x17F00: FrontEnd + 0x13A8 + table * 0x8C4). The front end's stop (0x122212)
        ///       clears four; the variable callbacks pick only the first three.
        std::array<ExternTable, 4> Variables;
        /// Movie containers available to Apt.
        ///
        /// @note The containers of movies loaded, as Loading.bin, which FindMovie (0x114280) searches, the front
        ///       end in its argument.
        std::array<GPointer<const Container>, ContainerCount> Containers;
        Padding<0x3710 - 0x36B8 - 4 * ContainerCount> Unknown36EC; ///< Unmapped bytes before StageScaleX.
        /// The page's stage in the frame's pixels per stage unit.
        float StageScaleX;
        float StageScaleY;                    ///< Frame pixels per vertical stage unit.
        Padding<0x381C - 0x3718> Unknown3718; ///< Unmapped bytes before PageState.
        std::uint32_t PageState;              ///< Current transition phase, RunningPage while the page is active.
        /// The page asked for, once Requested is 1.
        char TargetPage[32];
        /// The page shown: its movie's name, as "OptionsMenuXbox".
        char Page[32];
        Padding<0x3884 - 0x3860> Unknown3860; ///< Unmapped bytes before Requested.
        /// Pending transition flag.
        ///
        /// @note 1 while a transition to TargetPage is asked for (read at 0x124374).
        std::uint32_t Requested;
        Padding<4> Unknown3888; ///< Unmapped bytes before Leaving.
        /// Nonzero while the page shown goes out.
        std::uint32_t Leaving;
        Padding<4> Unknown3890; ///< Unmapped bytes before AllowAttractMode.
        /// Enables film playback on idle pages.
        ///
        /// @note FEAllowAttractMode: whether the attract film plays once the page is left idle, which the front
        ///       end's enter binds (0x1227A9).
        std::uint32_t AllowAttractMode;
        Padding<0x390F - 0x3898> Unknown3898; ///< Unmapped bytes before Ready.
        /// Indicates that the front end has started.
        ///
        /// @note Nonzero once the front end has started (read at 0x124358).
        std::uint8_t Ready;
        Padding<0x3948 - 0x3910> Unknown3910; ///< Unmapped bytes before FadeLeft.
        /// Part of the screen's fade still to play, from one to zero.
        ///
        /// @note Loading, missions and the menus set it to one and some wait for zero. Draw shows the picture from
        ///       it (0x121EEF), then takes off the frame's seconds on the way in, or twice those on the way out.
        float FadeLeft;
        std::uint8_t FadesIn; ///< Nonzero while the picture fades in from black, zero while it fades out.

        /// Guest cell pointing to the current menu system.
        ///
        /// @note Updated at 0x20F0DE; each state's render draws it from here (0x20B91B to 0x20BC0A). Null in a
        ///       mission.
        FOUNDRY_API static GPointer<GPointer<FrontEnd>>::Resolved Current;
        /// The films it plays, FilmCount of them.
        FOUNDRY_API static GPointer<FilmEntry>::Resolved Films;
        /// Nonzero selects the P suffix in the video filename (USA 0x20EE23).
        FOUNDRY_API static GPointer<std::uint8_t>::Resolved PALFilms;
        /// Language suffixes inserted by the film player (USA 0x20EE38).
        FOUNDRY_API static GPointer<std::array<GPointer<const char>, 8>>::Resolved FilmLanguages;
        /// Draws the front end over the frame: its films' surface, then Apt's movies through AptDisplay, within
        /// Draw2D's begin and end. The front end in EDI.
        FOUNDRY_API static GFunction<void()>::Resolved Draw;
        /// Makes the front end's text again, on its player.
        FOUNDRY_API static GFunction<void()>::Resolved RebuildText;
        /// Plays a menu cue on the title thread if the active bank provides it.
        ///
        /// @param sound Menu action, independent of the current movie.
        FOUNDRY_API static void PlayCue(Sound sound);
        /// Supplies the active bank's sound numbers to game callbacks when a native page replaces its movie.
        FOUNDRY_API static void RegisterMenuSounds();

        /// Plays a numbered front-end effect through the game's sound player.
        ///
        /// @note Plays a front end sound by its number: sprintf("%d"), then the sound of that name on the game's
        ///       sound player (0x1489D0, 0x148BF0); Apt's StartSound callback, which the game installs at
        ///       gAptFuncs + 0x5C (cdecl). Finds the player through SoundSystem::current without checking that it
        ///       is there.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved PlaySound;
        /// Sound identifiers recognized by LoadSound.
        ///
        /// @note The names LoadSound keeps the numbers of, the game's own strings: "p_scroll", "f_scroll" and
        ///       "f_map" (0x113DE0).
        FOUNDRY_API static GPointer<GPointer<const char>>::Resolved SoundNames;
        /// Associates a movie sound export with a playback number.
        ///
        /// @note Apt's LoadSound callback, which the game installs at gAptFuncs + 0x54: Apt hands it each sound
        ///       of a movie it loads, by the name a movie exports it by ("f_map.wav"), and its number. It keeps
        ///       the numbers of f_scroll, f_map and p_scroll, which the front end's natives play, and returns the
        ///       number (cdecl; the first argument is unused). FreeSound does nothing, so the numbers stay.
        FOUNDRY_API static GFunction<std::uint32_t(std::uint32_t, std::uint32_t, GPointer<const char>)>::Resolved LoadSound;
        /// Sets the front end up and starts Apt: calls installAptFuncs, starts Apt's allocator and calls
        /// AptInitialize. The front end in EDI.
        FOUNDRY_API static GPointer<void>::Resolved StartApt;
        /// Frees the movie slots, then AptShutdown and Apt's allocator. The front end in EBX.
        FOUNDRY_API static GPointer<void>::Resolved StopApt;
        /// Registers a native ActionScript calls by name: the name in ECX, the function pushed.
        FOUNDRY_API static GPointer<void>::Resolved RegisterNative;
        /// Starts the profile check requested at PRESS START.
        ///
        /// @note Natives the page groups register by these names (RegisterNative), which the front end's update
        ///       runs as a page's script asks (0x112F85): each takes the call's three parameters, Parameters
        ///       (cdecl).
        ///
        /// Has the boot's profile check run, PRESS START's action on Xbox (registered at 0x121117).
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved StartBootCheckProfile;
        /// The options' Back (optionsmenuxbox's SelectBack): where the settings changed, starts saving them to
        /// the profile; otherwise has the front end go back at once (registered beside StartBootCheckProfile).
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved StartAutosaveSettings;
        /// Arms the listener for the player's controller.
        ///
        /// @note With "0", has the front end take the next start press of any controller as the player's
        ///       (WaitingForStart, 0x11A807); registered at 0x11A858.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved ListenForPlayer;
        /// Binds a value to an extern variable's name hash in the front end's table: the front end in EDI, the
        /// hash in ESI, the value pushed.
        FOUNDRY_API static GPointer<void>::Resolved BindVariable;
        /// The movie named as the name in EAX says, its path and its PS2 names as the Xbox's taken, in the
        /// containers the front end has loaded, or null (stdcall: the name in EAX, in title memory).
        FOUNDRY_API static GFunction<GPointer<const ContainerEntry>(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<FrontEnd>)>::Resolved FindMovie;
        /// Copies the page to the previous page.
        FOUNDRY_API static GPointer<void>::Resolved RememberPage;
        /// Name of the placeholder loaded during a transition.
        ///
        /// @note "Empty", the movie with nothing in it that the front end loads between pages: the text the front
        ///       end's update compares the page with (0x12438A) and loads between pages (0x1244A2).
        FOUNDRY_API static GPointer<const char>::Resolved EmptyMovie;

        /// Reads the resolved menu cell.
        ///
        /// @return The front end borrowed from the game, or null in a mission.
        static FrontEnd* Get() noexcept
        {
            return Current->Get();
        }

        /// Reads the movie name bounded by its field size.
        ///
        /// @return A view into Page, valid until the game changes or destroys this front end.
        std::string_view GetPage() const noexcept
        {
            return std::string_view(Page, strnlen(Page, sizeof(Page)));
        }

        /// Compares two movie names with the title's ASCII case folding.
        ///
        /// @param left First caption.
        /// @param right Second caption.
        /// @return Whether the names match.
        FOUNDRY_API static bool SamePage(std::string_view left, std::string_view right) noexcept;

        /// Lists page destinations in the currently loaded containers.
        ///
        /// @return Distinct movie names in load order without overlays, shared assets and audio.
        FOUNDRY_API std::vector<std::string> GetLoadedPages() const;

        /// Checks for a pending transition.
        ///
        /// @return A view into TargetPage until the next change, empty unless Requested is one.
        std::string_view GetRequested() const noexcept
        {
            return Requested == 1 ? std::string_view(TargetPage, strnlen(TargetPage, sizeof(TargetPage))) : std::string_view();
        }

        /// Checks whether the running front end accepts a press.
        ///
        /// @return True when input is enabled and no transition is holding it off.
        bool TakesInput() const noexcept
        {
            return Ready && InputEnabled && !InputHeldOff;
        }

        /// Requests a transition by copying @p page into TargetPage.
        ///
        /// @param page Name of the destination movie.
        /// @return True on queuing the request. Empty names and names of 32 bytes or more leave the pending
        ///         request unchanged and return false.
        bool Open(std::string_view page) noexcept
        {
            if (page.empty() || page.size() >= sizeof(TargetPage))
            {
                return false;
            }
            page.copy(TargetPage, page.size());
            TargetPage[page.size()] = '\0';
            Requested = 1;
            return true;
        }
    };

    static_assert(offsetof(FrontEnd, Natives) == 0x4 && offsetof(FrontEnd, CallPending) == 0x374);
    static_assert(offsetof(FrontEnd, FunctionName) == 0x378 && offsetof(FrontEnd, Parameters) == 0x398);
    static_assert(offsetof(FrontEnd, Variables) + 2 * sizeof(ExternTable) == 0x2530);
    static_assert(offsetof(FrontEnd, Input) == 0x44C && offsetof(FrontEnd, WaitingForStart) == 0x450 && offsetof(FrontEnd, InputHeldOff) == 0x455);
    static_assert(offsetof(FrontEnd, Containers) == 0x36B8);
    static_assert(offsetof(FrontEnd, StageScaleX) == 0x3710 && offsetof(FrontEnd, StageScaleY) == 0x3714);
    static_assert(offsetof(FrontEnd, PageState) == 0x381C && offsetof(FrontEnd, Page) == 0x3840);
    static_assert(offsetof(FrontEnd, Requested) == 0x3884 && offsetof(FrontEnd, Leaving) == 0x388C);
    static_assert(offsetof(FrontEnd, AllowAttractMode) == 0x3894 && offsetof(FrontEnd, Ready) == 0x390F);
    static_assert(offsetof(FrontEnd, FadeLeft) == 0x3948 && offsetof(FrontEnd, FadesIn) == 0x394C);
}
