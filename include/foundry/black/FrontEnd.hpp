#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Container.hpp>
#include <foundry/black/Game.hpp>

#include <foundry/Padding.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

// BLACK's front end, its films and its sounds (USA default.xbe).
namespace black
{
    // The game's sound player, on which FrontEnd::PlaySound plays a sound by its name, one
    // of two ways as its byte at +0x254 says (0x11A636).
    struct SoundPlayer;

    // What the game's sound player is reached through from the sound system (0x11A623).
    struct SoundOutput
    {
        Padding<0x38> Unknown0;
        GPointer<SoundPlayer> Player;
    };

    static_assert(offsetof(SoundOutput, Player) == 0x38);

    // The sound system, which FrontEnd::PlaySound finds the sound player through without
    // checking that it is there (0x11A610 to 0x11A623).
    struct SoundSystem
    {
        Padding<0xD3C8> Unknown0;
        GPointer<SoundOutput> Output;

        // Null until the game makes it.
        FOUNDRY_API static GPointer<GPointer<SoundSystem>>::Resolved Current;

        static SoundSystem* Get() noexcept
        {
            return Current->Get();
        }

        // Whether the sound player is there for PlaySound to play on.
        bool IsPlayable() const noexcept
        {
            return Output && Output->Player;
        }
    };

    static_assert(offsetof(SoundSystem, Output) == 0xD3C8);

    // A playing film's decoder, which shows a frame each FrameLength of its clock and steps
    // the clock by ClockStep each update (0x206180). Both are the game's when the film
    // starts.
    struct FilmMovie
    {
        Padding<0x54> Unknown0;
        float FrameLength;
        float FrameTimestamp;
        float ClockStep;
    };

    static_assert(offsetof(FilmMovie, FrameLength) == 0x54 && offsetof(FilmMovie, ClockStep) == 0x5C);

    // The player of the front end's films: the logos, the attract loop, the menus'
    // backgrounds and the cinematics between missions.
    struct FilmPlayer
    {
        // The playing film's decoder, if any.
        GPointer<FilmMovie> Movie;
        Padding<0x84 - 0x4> Unknown4;
        // The film's file name, which 0x1F3640 copies in.
        char Name[8];
        Padding<0x1A8 - 0x8C> Unknown8C;
        // From 2 to 0x1C while a film plays (0x209D40, 0x1F3600); 0x37 once it is done.
        // From 4 on, its decoder runs.
        std::uint32_t State;
        Padding<0x1B9 - 0x1AC> Unknown1AC;
        // Ends the playing film, as a press does (0x1F3688).
        std::uint8_t Skip;
    };

    static_assert(offsetof(FilmPlayer, Name) == 0x84);
    static_assert(offsetof(FilmPlayer, State) == 0x1A8);
    static_assert(offsetof(FilmPlayer, Skip) == 0x1B9);

    // An entry of the film table (FrontEnd::films, read by the state's update from
    // 0x20EE3F): the format of its file name, as "LO_%s_%s" for the logos, filled with the
    // region's letter and the language's (0x20EE72), what the update starts it with
    // (0x20EE91), and whether the film is a menu's looping background (0x20EF19).
    struct FilmEntry
    {
        GPointer<const char> NameFormat;
        std::uint32_t Index;
        std::uint8_t Background;
        Padding<3> Unknown9;
    };

    static_assert(sizeof(FilmEntry) == 12);

    // What the player pressed, as the front end's input read at 0x118B70 leaves it for its
    // pages.
    enum class MenuInput : std::uint32_t
    {
        None = 0,
        Up = 1,
        Down = 2,
        Left = 3,
        Right = 4,
        Confirm = 5,
        Back = 6,
    };

    // The front end's state, the game state its menus run in, at Game + 0x20220 (vtable
    // 0x295314): it plays the front end's films. Its enter registers the natives that start
    // the game and enters each of its page groups; see docs/apt.md.
    struct FrontEndState
    {
        Padding<0x4C> Unknown0;
        // Updated by the state's update at 0x20F0DE, as this + 0x4C, which then reads its
        // state (0x20F0E6); StartVideo (0x1F8C34) passes it as Game + 0x2026C.
        FilmPlayer Films;
        // The film the update last started, which it starts Film in place of where they
        // differ (0x20ED20): 0 stops the one playing.
        std::uint32_t StartedFilm;
        // The film playing: an index into FrontEnd::films, which StartVideoPage writes as
        // Game + 0x2042C (0x1F8DE8) and the state's update reads (0x20ED1A).
        std::uint32_t Film;
        // Whether the film loops, FELoopFmv, which the state's enter binds (0x20F3E6).
        std::uint32_t LoopFilm;

        FOUNDRY_API static GPointer<void>::Resolved Enter;
        FOUNDRY_API static GPointer<void>::Resolved Update;
        FOUNDRY_API static GPointer<void>::Resolved Leave;

        // The game's, which it keeps whether or not it is in the front end.
        static FrontEndState* Get() noexcept
        {
            Game* const game = Game::Get();
            return game ? bjit::guest::ToPointer<FrontEndState>(bjit::guest::ToAddress(&game->FrontEndState)) : nullptr;
        }
    };

    static_assert(offsetof(FrontEndState, Films) == 0x4C);
    static_assert(offsetof(FrontEndState, Films) + offsetof(FilmPlayer, State) == 0x1F4);
    static_assert(offsetof(FrontEndState, StartedFilm) == 0x208 && offsetof(FrontEndState, Film) == 0x20C && offsetof(FrontEndState, LoopFilm) == 0x210);

    // A native a page's script can call: the hash of its name, as NameHash makes it, and
    // the function, which takes the call's parameters (0x112F85). Empty where Hash is 0.
    struct NativeEntry
    {
        std::uint32_t Hash;
        GPointer<void> Function;
    };

    static_assert(sizeof(NativeEntry) == 8);

    // A value a page's script reads and writes by name, through Apt's extern variable
    // callbacks (GetExternVariable 0x11EC50, SetExternVariable 0x114050), bound by a page
    // group (FrontEnd::BindVariable and its kin, 0x1146A0 and 0x114560).
    struct ExternVariable
    {
        enum class Kind : std::uint32_t
        {
            None = 0,
            Integer = 1,
            Float = 2,
            // A pointer to a UTF-16 string the game sets, in the Strings table, which text
            // fields named '&' and the name show (0x1145B0, 0x1185B6).
            WideText = 4,
            // A buffer of 32 characters, of which the setter writes at most 31 (0x1141AE).
            Text = 5,
        };

        Kind Type;
        // The bound value, in the group that bound it.
        GPointer<void> Value;
        // The name's hash; 0xFFFFFFFF where the entry is free.
        std::uint32_t Hash;
        // How many bindings share it.
        std::uint32_t Bindings;
        // Counted up by each read and write (0x17F2C, 0x11411E).
        std::uint32_t Accesses;
    };

    static_assert(sizeof(ExternVariable) == 0x14);

    // One of the front end's three variable tables (0x17F00).
    struct ExternTable
    {
        static constexpr std::size_t Capacity = 0x70;
        Padding<4> Unknown0;
        std::array<ExternVariable, Capacity> Entries;
    };

    static_assert(sizeof(ExternTable) == 0x8C4);

    // The front end: the Flash page its menus show, the natives and variables the page's
    // scripts reach, and the press it hands the page.
    struct FrontEnd
    {
        // PageState of a page that runs: loaded, and not in a transition.
        static constexpr std::uint32_t RunningPage = 2;
        // Leaving while the page's movie plays out to its last frame.
        static constexpr std::uint32_t PlayingOut = 2;
        static constexpr std::size_t NativeCount = 0x6E;
        static constexpr std::size_t ParameterCount = 3;
        static constexpr std::size_t ContainerCount = 13;
        // The entries of films.
        static constexpr std::uint32_t FilmCount = 26;

        // The tables the variable callbacks pick by the name's prefix: "HUD" names, hashed
        // without it, "FE" names, and the others (0x11EC50); and the strings text fields
        // show by '&' and the name, hashed without it, which a page's text looks up as it
        // is made (0x118574).
        enum class VariableTable : std::uint32_t
        {
            Other = 0,
            HUD = 1,
            FrontEnd = 2,
            Strings = 3,
        };

        // The front end's sounds, f_start.wav to f_scroll.wav of FEAudio.awd, by their
        // numbers in it, which PlaySound takes.
        enum class Sound : std::uint32_t
        {
            Start = 1,
            ScBack = 2,
            Confirm = 3,
            Back = 4,
            Collapse = 5,
            Expand = 6,
            Cancel = 7,
            Proceed = 8,
            Map = 9,
            Scroll = 10,
        };

        Padding<4> Unknown0;
        // Filled by RegisterNative (0x112FC0), each page group's enter.
        std::array<NativeEntry, NativeCount> Natives;
        // FEFunctionTrigger: 1 while a call a page's script made waits for the front end's
        // update (0x12465C), which runs the native named FunctionName with the parameters
        // and clears it (0x112F30). The virtual keyboard's UpdateString is one.
        std::uint32_t CallPending;
        // FEFunctionName.
        char FunctionName[32];
        // FEFunctionParam1 to 3, each 60 characters, of which the setter writes at most 31.
        std::array<std::array<char, 60>, ParameterCount> Parameters;
        // This frame's press, which the update at 0x124330 reads into the page after the
        // input read; None once taken.
        MenuInput Input;
        // Nonzero while a page waits for a press to start, as the title screen does.
        std::uint32_t WaitingForStart;
        std::uint8_t InputEnabled;
        // Set while a press is held off, as between pages.
        std::uint8_t InputHeldOff;
        Padding<0x13A8 - 0x456> Unknown456;
        // By VariableTable (0x17F00: FrontEnd + 0x13A8 + table * 0x8C4). The front end's stop
        // (0x122212) clears four; the variable callbacks pick only the first three.
        std::array<ExternTable, 4> Variables;
        // The containers of movies loaded, as Loading.bin, which FindMovie (0x114280)
        // searches, the front end in its argument.
        std::array<GPointer<const Container>, ContainerCount> Containers;
        Padding<0x3710 - 0x36B8 - 4 * ContainerCount> Unknown36EC;
        // The page's stage in the frame's pixels per stage unit.
        float StageScaleX;
        float StageScaleY;
        Padding<0x381C - 0x3718> Unknown3718;
        std::uint32_t PageState;
        // The page asked for, once Requested is 1.
        char TargetPage[32];
        // The page shown: its movie's name, as "OptionsMenuXbox".
        char Page[32];
        Padding<0x3884 - 0x3860> Unknown3860;
        // 1 while a transition to TargetPage is asked for (read at 0x124374).
        std::uint32_t Requested;
        Padding<4> Unknown3888;
        // Nonzero while the page shown goes out.
        std::uint32_t Leaving;
        Padding<4> Unknown3890;
        // FEAllowAttractMode: whether the attract film plays once the page is left idle,
        // which the front end's enter binds (0x1227A9).
        std::uint32_t AllowAttractMode;
        Padding<0x390F - 0x3898> Unknown3898;
        // Nonzero once the front end has started (read at 0x124358).
        std::uint8_t Ready;

        // Updated at 0x20F0DE; each state's render draws it from here (0x20B91B to
        // 0x20BC0A). Null in a mission.
        FOUNDRY_API static GPointer<GPointer<FrontEnd>>::Resolved Current;
        // The films it plays, FilmCount of them.
        FOUNDRY_API static GPointer<FilmEntry>::Resolved Films;
        // Draws the front end over the frame: its films' surface, then Apt's movies through
        // AptDisplay, within Draw2D's begin and end. The front end in EDI.
        FOUNDRY_API static GFunction<void()>::Resolved Draw;
        // Makes the front end's text again, on its player.
        FOUNDRY_API static GFunction<void()>::Resolved RebuildText;
        // Plays a front end sound by its number: sprintf("%d"), then the sound of that name
        // on the game's sound player (0x1489D0, 0x148BF0); Apt's StartSound callback, which
        // the game installs at gAptFuncs + 0x5C (cdecl). Finds the player through
        // SoundSystem::current without checking that it is there.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved PlaySound;
        // The names LoadSound keeps the numbers of, the game's own strings: "p_scroll",
        // "f_scroll" and "f_map" (0x113DE0).
        FOUNDRY_API static GPointer<GPointer<const char>>::Resolved SoundNames;
        // Apt's LoadSound callback, which the game installs at gAptFuncs + 0x54: Apt hands it
        // each sound of a movie it loads, by the name a movie exports it by ("f_map.wav"),
        // and its number. It keeps the numbers of f_scroll, f_map and p_scroll, which the
        // front end's natives play, and returns the number (cdecl; the first argument is
        // unused). FreeSound does nothing, so the numbers stay.
        FOUNDRY_API static GFunction<std::uint32_t(std::uint32_t, std::uint32_t, GPointer<const char>)>::Resolved LoadSound;
        // Sets the front end up and starts Apt: calls installAptFuncs, starts Apt's allocator
        // and calls AptInitialize. The front end in EDI.
        FOUNDRY_API static GPointer<void>::Resolved StartApt;
        // Frees the movie slots, then AptShutdown and Apt's allocator. The front end in EBX.
        FOUNDRY_API static GPointer<void>::Resolved StopApt;
        // Registers a native ActionScript calls by name: the name in ECX, the function
        // pushed.
        FOUNDRY_API static GPointer<void>::Resolved RegisterNative;
        // Natives the page groups register by these names (RegisterNative), which the front
        // end's update runs as a page's script asks (0x112F85): each takes the call's three
        // parameters, Parameters (cdecl).
        //
        // Has the boot's profile check run, PRESS START's action on Xbox (registered at
        // 0x121117).
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved StartBootCheckProfile;
        // The options' Back (optionsmenuxbox's SelectBack): where the settings changed,
        // starts saving them to the profile; otherwise has the front end go back at once
        // (registered beside StartBootCheckProfile).
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved StartAutosaveSettings;
        // With "0", has the front end take the next start press of any controller as the
        // player's (WaitingForStart, 0x11A807); registered at 0x11A858.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved ListenForPlayer;
        // Binds a value to an extern variable's name hash in the front end's table: the front
        // end in EDI, the hash in ESI, the value pushed.
        FOUNDRY_API static GPointer<void>::Resolved BindVariable;
        // The movie named as the name in EAX says, its path and its PS2 names as the Xbox's
        // taken, in the containers the front end has loaded, or null (stdcall: the name in
        // EAX, in title memory).
        FOUNDRY_API static GFunction<GPointer<const ContainerEntry>(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<FrontEnd>)>::Resolved FindMovie;
        // Copies the page to the previous page.
        FOUNDRY_API static GPointer<void>::Resolved RememberPage;
        // "Empty", the movie with nothing in it that the front end loads between pages: the
        // text the front end's update compares the page with (0x12438A) and loads between
        // pages (0x1244A2).
        FOUNDRY_API static GPointer<const char>::Resolved EmptyMovie;

        static FrontEnd* Get() noexcept
        {
            return Current->Get();
        }

        std::string_view GetPage() const noexcept
        {
            return std::string_view(Page, strnlen(Page, sizeof(Page)));
        }

        std::string_view GetRequested() const noexcept
        {
            return Requested == 1 ? std::string_view(TargetPage, strnlen(TargetPage, sizeof(TargetPage))) : std::string_view();
        }

        bool TakesInput() const noexcept
        {
            return Ready && InputEnabled && !InputHeldOff;
        }

        // Asks for a transition to page, as the page's own scripts do.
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
}
