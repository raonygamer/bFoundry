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

/// BLACK's game layouts and symbol inventory.
///
/// @note The game's functions and data the runtime has inventoried, each at its place in the USA release
///       (symbols/include/black/Symbols.hpp), a function with the code that shows it is there, by the game's own names where
///       they are known and otherwise named for what they do. The runtime finds them as it starts; each is null
///       where the release being run differs. Every one is also named in the symbol table by its name here, as
///       "FrontEnd::draw", for mods that look the game up by name.
namespace black
{
    using foundry::GFunction;
    using foundry::GPointer;
    using foundry::InRegister;
    using foundry::SymbolKind;

    struct Font;

    /// Guest convention in which the caller pops stack arguments.
    inline constexpr auto Cdecl = bjit::guest::CallingConvention::Cdecl;
    /// Guest convention in which the callee pops stack arguments.
    inline constexpr auto Stdcall = bjit::guest::CallingConvention::Stdcall;

    /// The game's own heap, through its C runtime, which takes its own lock.
    struct Allocator
    {
        /// Allocates the requested byte count on the title's heap and returns null on failure.
        FOUNDRY_API static GFunction<GPointer<void>(std::uint32_t)>::Resolved Malloc;
        /// Resizes a title allocation, returning the replacement address or null on failure.
        FOUNDRY_API static GFunction<GPointer<void>(GPointer<void>, std::uint32_t)>::Resolved Realloc;
        /// Gives an allocation back to the title's C runtime.
        FOUNDRY_API static GFunction<void(GPointer<void>)>::Resolved Free;
        /// Takes storage for a level's objects: from the level's arena on the loader's thread, else from Malloc.
        ///
        /// @note (arenas in EAX, bytes in EDI): plain ret. The caller leaves the alignment it wants in the arena
        ///       (0x1D1A1B), which Malloc's branch ignores (0x1F3FEA). Nothing taken is ever given back.
        FOUNDRY_API static GFunction<GPointer<void>(InRegister<bjit::guest::Register::EAX, GPointer<void>>, InRegister<bjit::guest::Register::EDI, std::uint32_t>)>::Resolved Reserve;
    };

    /// Starting the campaign's missions, at the level and stage Game names.
    struct Mission
    {
        /// Number of playable entries in Levels.
        ///
        /// @note The levels in the campaign's order (0x288648, which the mission selector reads): 0, 1, 5, 3, 4,
        ///       6, 7 and 8; level 2 is not on the disc.
        static constexpr std::size_t Count = 8;
        /// Level IDs indexed by mission selector position.
        FOUNDRY_API static GPointer<const std::uint8_t>::Resolved Levels;
        /// Launches the configured level and stage through the opening film.
        ///
        /// @note StartNewMission (0x20DEF0), a native, past setting level 0, stage 1: from the front end, plays
        ///       the level's opening film through the FMVPlayer page, then enters the mission's state, which
        ///       loads the level and stage set. Takes the native's parameters.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved StartNew;
        /// RestartMission, the pause menu's native: takes the front end's movie off and enters the mission's
        /// state again at stage 1, which loads the level set.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved Restart;
        /// Continues from the checkpoint selected on the failed mission page (0x1240D0).
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved Continue;
        /// Leaves play through QuitLevel, clearing the pause menu before changing states.
        /// @note Registered at 0x12495E. Unlike QuitFromMissionFailed this calls 0x114460.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved Quit;
        /// Returns to the front end from the failed page through QuitFromMissionFailed.
        /// @note Registered at 0x12483D. Both exits queue Game::FrontEndState via 0x20DCA0.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved QuitFailed;
    };

    /// Player controller assignment made by the front end.
    struct Input
    {
        /// Controller mapping selected at PRESS START.
        ///
        /// @note Set once PRESS START takes a controller as the player's (0x11A750); null until then, when no
        ///       mission can start.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved Map;

        /// Makes the first port the player's, as PRESS START's listener does on a press (0x11A7B6).
        ///
        /// @return False before the game, its front end and its pad sampler exist.
        FOUNDRY_API static bool AssignPlayer() noexcept;
    };

    /// Brightness control shared by the picture setup page and the display.
    struct PictureSetup
    {
        /// The brightness the picture setup's page reads back, from 0 to 100.
        FOUNDRY_API static GPointer<std::int32_t>::Resolved Brightness;
    };

    /// The language the game plays in.
    struct Language
    {
        /// Selected language index into SpeechSuffixes.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved Current;
        /// The speech files' suffixes, by the language's index: "EN", "FR" and so on.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved SpeechSuffixes;
    };

    /// Text and drawing data for the HUD's pickup prompts.
    struct Pickups
    {
        /// The positions and texture coordinates the pickups' lines are drawn with.
        FOUNDRY_API static GPointer<std::array<float, 2>>::Resolved Positions;
        FOUNDRY_API static GPointer<float>::Resolved Coordinates; ///< Texture coordinates paired with Positions.
        /// The text the HUD shows for the buttons of the pickups' four actions.
        FOUNDRY_API static GPointer<std::array<GPointer<const char>, 4>>::Resolved Prompts;
        /// Lays out a pickup's line, the run's font and text at its start: whether it did.
        FOUNDRY_API static GFunction<std::int32_t(std::uint32_t, std::uint32_t)>::Resolved LayOutLine;
    };

    /// Disc I/O for streaming sound.
    struct SoundStreams
    {
        /// Reads the streams' names and posts their disc jobs.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved Service;
        /// Completion callback that releases a stream's open and closing flags.
        ///
        /// @note The disc jobs' callbacks: a close's clears the slot's open and closing states, a read's its
        ///       reading state. Their signatures are not known yet.
        FOUNDRY_API static GPointer<void>::Resolved Closed;
        /// Completion callback that clears the stream's reading state.
        FOUNDRY_API static GPointer<void>::Resolved ReadFinished;
    };

    /// The front end's films; their signatures are not known yet.
    struct Movie
    {
        /// Loads one of the front end's Flash movies, the movie in EAX.
        FOUNDRY_API static GPointer<void>::Resolved Load;
    };

    /// Selection of the film passed to the decoder.
    struct MoviePlayer
    {
        /// Makes the path of the film the player in ESI is to play.
        FOUNDRY_API static GPointer<void>::Resolved PreparePath;
    };

    /// File input for a front-end film.
    struct MovieStream
    {
        /// Opens a film's file for its decoder.
        FOUNDRY_API static GPointer<void>::Resolved Open;
    };

    /// Xbox kernel imports used by the game.
    ///
    /// @note bKRNL binds the title's imported calls to `0x80000000 | ordinal`.
    struct Kernel
    {
        /// Reserves GPU-visible bytes in the physical window.
        ///
        /// @note MmAllocateContiguousMemory(size) is kernel ordinal 165.
        FOUNDRY_API static GFunction<GPointer<std::uint8_t>(std::uint32_t)>::Resolved MmAllocateContiguousMemory;
    };

    /// The XDK's Direct3D, where bRunner leaves it as the title's code.
    struct D3DDevice
    {
        /// Binds a guest texture to a stage through D3DDevice_SetTexture(stage, texture).
        FOUNDRY_API static GFunction<void(std::uint32_t, bjit::guest::Address)>::Resolved SetTexture;
    };

    /// Localized text indexed by the game's string IDs.
    struct StringTable
    {
        /// Table for the language currently on screen.
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved Current;
        /// Lookup words for the game's name hash.
        ///
        /// @note The 256 words string IDs hash by, which the game's hash of a name (0xBF2A0, which the lookup by
        ///       name at 0x1F3AC0 calls) reads at 0xBF2BD.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved HashTable;
        /// The string with an ID in the language shown, or null; the table in ECX.
        FOUNDRY_API static GFunction<GPointer<const char>(InRegister<bjit::guest::Register::ECX, bjit::guest::Address>, std::uint32_t)>::Resolved Lookup;
    };

    /// The front end's confirmation, as quitting asks it.
    struct ConfirmWarning
    {
        /// Binding for the heading of a confirmation dialog.
        ///
        /// @note Its title's and its body's text bindings, which SetupConfirmWarning sets (0x11A6A3, 0x11A6BA).
        FOUNDRY_API static GPointer<void>::Resolved Title;
        FOUNDRY_API static GPointer<void>::Resolved Body; ///< Binding for the explanation below the heading.
        /// Changes a confirmation text binding.
        ///
        /// @note Sets one of its texts, with the text binding in EAX and the text in EBX, as SetupConfirmWarning
        ///       (0x11A660) does.
        FOUNDRY_API static GFunction<void()>::Resolved SetText;
    };

    /// Active animation pool.
    ///
    /// @note EA's Apt, the front end's Flash player, by Apt's own names where Castaway's Apt has them; its types'
    ///       own functions and data are on them, in foundry::apt.
    ///       _AptGetAnimationAtLevel reads the pool pointer at 0x0F3E23.
    FOUNDRY_API extern GPointer<GPointer<foundry::apt::AnimationPool>>::Resolved gpPool;
    /// Interpreter shared by Apt movies.
    ///
    /// @note The ActionScript machine, whose stack AptCallFunction pushes its arguments on (0x1015E0).
    FOUNDRY_API extern GPointer<foundry::apt::ActionInterpreter>::Resolved gAptActionInterpreter;
    /// One while loaded movies can run.
    FOUNDRY_API extern GPointer<std::uint32_t>::Resolved aptReady;
    /// Apt's clock, in milliseconds, at its last frame.
    FOUNDRY_API extern GPointer<std::uint32_t>::Resolved aptTick;
    /// The game's callbacks, which AptInitialize keeps a pointer to.
    FOUNDRY_API extern GPointer<foundry::apt::UserFunctions>::Resolved gAptFuncs;
    /// Stores the game's callbacks in gAptFuncs.
    FOUNDRY_API extern GFunction<void()>::Resolved installAptFuncs;

    /// Reports the embedded Apt build string.
    ///
    /// @note "Apt-0.19.02 built on Fri Apr 8 14:47:02 2005".
    FOUNDRY_API extern GFunction<GPointer<const char>()>::Resolved AptGetVersion;
    /// Starts Apt with the game's AptInitParmsT after AptAllocatorInitialize.
    FOUNDRY_API extern GPointer<void>::Resolved AptInitialize;
    /// Stops Apt before its memory pools are released.
    FOUNDRY_API extern GPointer<void>::Resolved AptShutdown;
    /// Configures Apt's allocator from four pool sizes.
    FOUNDRY_API extern GPointer<void>::Resolved AptAllocatorInitialize;
    /// Releases Apt's memory pools after shutdown.
    FOUNDRY_API extern GPointer<void>::Resolved AptAllocatorShutdown;
    /// Finishes loading a movie the game's pfnLoadAnimation found.
    FOUNDRY_API extern GPointer<void>::Resolved AptCompleteAnimationAsyncLoad;
    /// Loads the movie named by the argument into the level whose target ("_level%d") is in EAX.
    FOUNDRY_API extern GPointer<void>::Resolved aptLoadMovie;
    /// The value of the variable at a path such as "Main._currentframe".
    FOUNDRY_API extern GPointer<void>::Resolved aptGetVariable;

    /// Calls an ActionScript method with text arguments.
    ///
    /// @note The target path is in EAX. The stack holds method, optional result buffer, count and that many
    ///       strings. A result buffer must hold the complete returned text.
    FOUNDRY_API extern GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<const char>, GPointer<char>, std::int32_t, ...)>::Resolved AptCallFunction;
    /// Calls an ActionScript method as AptCallFunction does, passing pointers to AptValue objects in place of
    /// strings.
    FOUNDRY_API extern GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, GPointer<const char>, GPointer<char>, std::int32_t, ...)>::Resolved AptCallFunctionWithValues;
    /// Sets the variable at the given level-zero path to the supplied text.
    FOUNDRY_API extern GFunction<void(GPointer<const char>, GPointer<const char>)>::Resolved AptSetVariable;
    /// Finds a movie by its level.
    ///
    /// @note Castaway's _AptGetAnimationAtLevel: the movie at the level in EAX.
    FOUNDRY_API extern GFunction<GPointer<foundry::apt::CIH>(InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved AptGetAnimationAtLevel;
    /// Advances the movies by milliseconds, running each frame their timelines reach.
    FOUNDRY_API extern GFunction<void(std::uint32_t)>::Resolved AptAdvance;
    /// Draws the movies in the pool.
    ///
    /// @note AptDisplay(levels, a, b) receives the display list in ECX.
    FOUNDRY_API extern GFunction<void(std::uint32_t, std::uint32_t)>::Resolved AptDisplay;

    /// Enumerates the symbols the runtime resolves at startup.
    ///
    /// @return A view of static storage. The referenced slots retain the resolution results for the running
    ///         title.
    FOUNDRY_API std::span<foundry::detail::ResolvedAddress* const> GetSymbols() noexcept;
}
