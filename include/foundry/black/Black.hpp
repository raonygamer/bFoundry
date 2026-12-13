#pragma once

#include <foundry/Export.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/GPointer.hpp>

#include <array>
#include <cstdint>
#include <span>

namespace foundry::apt
{
    struct ActionInterpreter;
    struct AnimationPool;
    struct Bounds;
    struct CIH;
    struct ConstantFile;
    struct EAString;
    struct String;
    struct StringData;
    struct UserFunctions;
    struct Value;
}

// The game's functions and data the runtime has inventoried, each at its place in the USA
// release (src/black/Black.cpp), a function with the code that shows it is there, by the
// game's own names where they are known and otherwise named for what they do. The runtime
// finds them as it starts; each is null where the release being run differs. Every one is
// also named in the symbol table by its name here, as "FrontEnd::draw", for mods that look
// the game up by name.
namespace black
{
    using foundry::GFunction;
    using foundry::GPointer;
    using foundry::InRegister;
    using foundry::SymbolKind;

    struct Font;

    inline constexpr auto Cdecl = bjit::guest::CallingConvention::Cdecl;
    inline constexpr auto Stdcall = bjit::guest::CallingConvention::Stdcall;

    // The game's own heap, through its C runtime, which takes its own lock.
    struct Allocator
    {
        FOUNDRY_API static GFunction<GPointer<void>(std::uint32_t)>::Resolved Malloc;
        FOUNDRY_API static GFunction<GPointer<void>(GPointer<void>, std::uint32_t)>::Resolved Realloc;
        FOUNDRY_API static GFunction<void(GPointer<void>)>::Resolved Free;
    };

    // Starting the campaign's missions, at the level and stage Game names.
    struct Mission
    {
        // The levels in the campaign's order (0x288648, which the mission selector reads):
        // 0, 1, 5, 3, 4, 6, 7 and 8; level 2 is not on the disc.
        static constexpr std::size_t Count = 8;
        FOUNDRY_API static GPointer<const std::uint8_t>::Resolved Levels;
        // StartNewMission (0x20DEF0), a native, past setting level 0, stage 1: from the front
        // end, plays the level's opening film through the FMVPlayer page, then enters the
        // mission's state, which loads the level and stage set. Takes the native's
        // parameters.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved StartNew;
        // RestartMission, the pause menu's native: takes the front end's movie off and
        // enters the mission's state again at stage 1, which loads the level set.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved Restart;
    };

    struct Input
    {
        // Set once PRESS START takes a controller as the player's (0x11A750); null until
        // then, when no mission can start.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved Map;
    };

    struct PictureSetup
    {
        // The brightness the picture setup's page reads back, from 0 to 100.
        FOUNDRY_API static GPointer<std::int32_t>::Resolved Brightness;
    };

    // The language the game plays in.
    struct Language
    {
        // Its index.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved Current;
        // The speech files' suffixes, by the language's index: "EN", "FR" and so on.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved SpeechSuffixes;
    };

    struct Pickups
    {
        // The positions and texture coordinates the pickups' lines are drawn with.
        FOUNDRY_API static GPointer<std::array<float, 2>>::Resolved Positions;
        FOUNDRY_API static GPointer<float>::Resolved Coordinates;
        // The text the HUD shows for the buttons of the pickups' four actions.
        FOUNDRY_API static GPointer<std::array<GPointer<const char>, 4>>::Resolved Prompts;
        // Lays out a pickup's line, the run's font and text at its start: whether it did.
        FOUNDRY_API static GFunction<std::int32_t(std::uint32_t, std::uint32_t)>::Resolved LayOutLine;
    };

    struct SoundStreams
    {
        // Reads the streams' names and posts their disc jobs.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved Service;
        // The disc jobs' callbacks: a close's clears the slot's open and closing states, a
        // read's its reading state. Their signatures are not known yet.
        FOUNDRY_API static GPointer<void>::Resolved Closed;
        FOUNDRY_API static GPointer<void>::Resolved ReadFinished;
    };

    // The front end's films; their signatures are not known yet.
    struct Movie
    {
        // Loads one of the front end's Flash movies, the movie in EAX.
        FOUNDRY_API static GPointer<void>::Resolved Load;
    };

    struct MoviePlayer
    {
        // Makes the path of the film the player in ESI is to play.
        FOUNDRY_API static GPointer<void>::Resolved PreparePath;
    };

    struct MovieStream
    {
        // Opens a film's file for its decoder.
        FOUNDRY_API static GPointer<void>::Resolved Open;
    };

    // The Xbox kernel's exports the title imports, which it calls through 0x80000000 | the
    // export's ordinal, as bKRNL binds them.
    struct Kernel
    {
        // MmAllocateContiguousMemory(size), ordinal 165: memory the GPU reads, in the
        // physical window.
        FOUNDRY_API static GFunction<GPointer<std::uint8_t>(std::uint32_t)>::Resolved MmAllocateContiguousMemory;
    };

    // The XDK's Direct3D, where bRunner leaves it as the title's code.
    struct D3DDevice
    {
        // D3DDevice_SetTexture(stage, texture).
        FOUNDRY_API static GFunction<void(std::uint32_t, bjit::guest::Address)>::Resolved SetTexture;
    };

    struct StringTable
    {
        // The game's, in the language shown.
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved Current;
        // The 256 words string IDs hash by, which the game's hash of a name (0xBF2A0, which
        // the lookup by name at 0x1F3AC0 calls) reads at 0xBF2BD.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved HashTable;
        // The string with an ID in the language shown, or null; the table in ECX.
        FOUNDRY_API static GFunction<GPointer<const char>(InRegister<bjit::guest::Register::ECX, bjit::guest::Address>, std::uint32_t)>::Resolved Lookup;
    };

    // The front end's confirmation, as quitting asks it.
    struct ConfirmWarning
    {
        // Its title's and its body's text bindings, which SetupConfirmWarning sets
        // (0x11A6A3, 0x11A6BA).
        FOUNDRY_API static GPointer<void>::Resolved Title;
        FOUNDRY_API static GPointer<void>::Resolved Body;
        // Sets one of its texts, with the text binding in EAX and the text in EBX, as
        // SetupConfirmWarning (0x11A660) does.
        FOUNDRY_API static GFunction<void()>::Resolved SetText;
    };

    // EA's Apt, the front end's Flash player, by Apt's own names where Castaway's Apt has
    // them; its types' own functions and data are on them, in foundry::apt.
    //
    // The animation pool, which _AptGetAnimationAtLevel reads at 0x0F3E23.
    FOUNDRY_API extern GPointer<GPointer<foundry::apt::AnimationPool>>::Resolved gpPool;
    // The ActionScript machine, whose stack AptCallFunction pushes its arguments on
    // (0x1015E0).
    FOUNDRY_API extern GPointer<foundry::apt::ActionInterpreter>::Resolved gAptActionInterpreter;
    // One once Apt has loaded its movies and runs them.
    FOUNDRY_API extern GPointer<std::uint32_t>::Resolved aptReady;
    // Apt's clock, in milliseconds, at its last frame.
    FOUNDRY_API extern GPointer<std::uint32_t>::Resolved aptTick;
    // The game's callbacks, which AptInitialize keeps a pointer to.
    FOUNDRY_API extern GPointer<foundry::apt::UserFunctions>::Resolved gAptFuncs;
    // Stores the game's callbacks in gAptFuncs.
    FOUNDRY_API extern GFunction<void()>::Resolved installAptFuncs;

    // "Apt-0.19.02 built on Fri Apr 8 14:47:02 2005".
    FOUNDRY_API extern GFunction<GPointer<const char>()>::Resolved AptGetVersion;
    // (parms): starts Apt with the game's AptInitParmsT, after AptAllocatorInitialize.
    FOUNDRY_API extern GPointer<void>::Resolved AptInitialize;
    FOUNDRY_API extern GPointer<void>::Resolved AptShutdown;
    // (four pool sizes): Apt's own allocator.
    FOUNDRY_API extern GPointer<void>::Resolved AptAllocatorInitialize;
    FOUNDRY_API extern GPointer<void>::Resolved AptAllocatorShutdown;
    // Finishes loading a movie the game's pfnLoadAnimation found.
    FOUNDRY_API extern GPointer<void>::Resolved AptCompleteAnimationAsyncLoad;
    // Loads the movie named by the argument into the level whose target ("_level%d") is in
    // EAX.
    FOUNDRY_API extern GPointer<void>::Resolved aptLoadMovie;
    // The value of the variable at a path such as "Main._currentframe".
    FOUNDRY_API extern GPointer<void>::Resolved aptGetVariable;

    // (method, result, count, ...): calls method of the target whose path is in EAX with
    // count texts after it, and copies its result into result where that is not null.
    FOUNDRY_API extern GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<const char>, GPointer<char>, std::int32_t, ...)>::Resolved AptCallFunction;
    // As AptCallFunction, with count AptValue* after it.
    FOUNDRY_API extern GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<const char>, GPointer<char>, std::int32_t, ...)>::Resolved AptCallFunctionWithValues;
    // (path, text): sets the variable at path from level 0 to text.
    FOUNDRY_API extern GFunction<void(GPointer<const char>, GPointer<const char>)>::Resolved AptSetVariable;
    // Castaway's _AptGetAnimationAtLevel: the movie at the level in EAX.
    FOUNDRY_API extern GFunction<GPointer<foundry::apt::CIH>(InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved AptGetAnimationAtLevel;
    // Advances the movies by milliseconds, running each frame their timelines reach.
    FOUNDRY_API extern GFunction<void(std::uint32_t)>::Resolved AptAdvance;
    // (levels, a, b): draws the movies, the pool's display list in ECX.
    FOUNDRY_API extern GFunction<void(std::uint32_t, std::uint32_t)>::Resolved AptDisplay;

    // Every symbol above, for the runtime to find as it starts.
    FOUNDRY_API std::span<foundry::detail::ResolvedAddress* const> GetSymbols() noexcept;
}
