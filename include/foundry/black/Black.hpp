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
    struct EAString;
    struct String;
    struct StringData;
    struct UserFunctions;
    struct Value;
}

namespace foundry::fixes::layout
{
    struct AnimationController;
    struct ContainerEntry;
    struct FilmEntry;
    struct FrontEnd;
    struct Game;
    struct PhysicsSystem;
    struct WeaponInstance;
    struct World;
}

namespace foundry::interface::draw2d
{
    struct BatchVertex;
}

namespace foundry::interface::layout
{
    struct Display;
    struct GammaRamp;
    struct HUDAnchor;
    struct Viewport;
}

namespace foundry::ui
{
    struct Font;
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

    inline constexpr auto Cdecl = bjit::CallingConvention::Cdecl;
    inline constexpr auto Stdcall = bjit::CallingConvention::Stdcall;

    // The game's own heap, through its C runtime, which takes its own lock.
    struct Allocator
    {
        FOUNDRY_API static GFunction<GPointer<void>(std::uint32_t)>::Resolved malloc;
        FOUNDRY_API static GFunction<GPointer<void>(GPointer<void>, std::uint32_t)>::Resolved realloc;
        FOUNDRY_API static GFunction<void(GPointer<void>)>::Resolved free;
    };

    // The game: its clock, its state, its options and its fonts.
    struct Game
    {
        FOUNDRY_API static GPointer<GPointer<foundry::fixes::layout::Game>>::Resolved current;
        // (game, name): the game's font a movie's font named name is drawn in, as Apt's text
        // asks for it: "ITC Machine Std" the first, "Eurostile LT Std" the second (the names
        // at 0x29D998), and the first for any other.
        FOUNDRY_API static GFunction<GPointer<foundry::ui::Font>(GPointer<foundry::fixes::layout::Game>, GPointer<const char>)>::Resolved fontNamed;
    };

    // The level being played.
    struct World
    {
        // Null outside a level.
        FOUNDRY_API static GPointer<GPointer<foundry::fixes::layout::World>>::Resolved current;
        // Waits for the world's loader at the end of each frame; its argument is not known.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved waitForLoader;
    };

    // Starting the campaign's missions, at the level and stage layout::Game names.
    struct Mission
    {
        // The levels in the campaign's order (0x288648, which the mission selector reads):
        // 0, 1, 5, 3, 4, 6, 7 and 8; level 2 is not on the disc.
        static constexpr std::size_t Count = 8;
        FOUNDRY_API static GPointer<const std::uint8_t>::Resolved levels;
        // StartNewMission (0x20DEF0), a native, past setting level 0, stage 1: from the front
        // end, plays the level's opening film through the FMVPlayer page, then enters the
        // mission's state, which loads the level and stage set. Takes the native's
        // parameters.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved startNew;
        // RestartMission, the pause menu's native: takes the front end's movie off and
        // enters the mission's state again at stage 1, which loads the level set.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved restart;
    };

    struct Input
    {
        // Set once PRESS START takes a controller as the player's (0x11A750); null until
        // then, when no mission can start.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved map;
    };

    struct GameTimer
    {
        // The frames shown, which a clock's update compares with the last it saw (0xBE3F3).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved frame;
        // The seconds of a step at the console's frame rate: a thirtieth.
        FOUNDRY_API static GPointer<float>::Resolved retailStep;
    };

    struct PhysicsSystem
    {
        FOUNDRY_API static GPointer<GPointer<foundry::fixes::layout::PhysicsSystem>>::Resolved current;
    };

    // The TV's shape, and the views and the 2D stage set up for it.
    struct Display
    {
        // Read by the view setup at 0x15A960.
        FOUNDRY_API static GPointer<GPointer<foundry::interface::layout::Display>>::Resolved current;
        // The gamma ramp the game's picture is shown through, which 0x176360 builds from the
        // display's brightness, colour gains and fade.
        FOUNDRY_API static GPointer<const foundry::interface::layout::GammaRamp>::Resolved gammaRamp;
        // The viewport the game draws into, in pixels of its 640 by 480 frame.
        FOUNDRY_API static GPointer<foundry::interface::layout::Viewport>::Resolved viewport;
        // How far the Flash stage reaches past each side of 640 at the display's aspect:
        // 106.67 = 320 × (16:9 ÷ 4:3 − 1) for a widescreen TV, which the view setup reads.
        FOUNDRY_API static GPointer<float>::Resolved stageInset;
    };

    struct PictureSetup
    {
        // The brightness the picture setup's page reads back, from 0 to 100.
        FOUNDRY_API static GPointer<std::int32_t>::Resolved brightness;
    };

    // The language the game plays in.
    struct Language
    {
        // Its index.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved current;
        // The speech files' suffixes, by the language's index: "EN", "FR" and so on.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved speechSuffixes;
    };

    struct FrontEnd
    {
        // Null in a mission.
        FOUNDRY_API static GPointer<GPointer<foundry::fixes::layout::FrontEnd>>::Resolved current;
        // The films it plays, layout::FilmCount of them.
        FOUNDRY_API static GPointer<foundry::fixes::layout::FilmEntry>::Resolved films;
        // Draws the front end over the frame: its films' surface, then Apt's movies through
        // AptDisplay, within Draw2D's begin and end. The front end in EDI.
        FOUNDRY_API static GFunction<void()>::Resolved draw;
        // Makes the front end's text again, on its player.
        FOUNDRY_API static GFunction<void()>::Resolved rebuildText;
        // The front end's sounds, f_start.wav to f_scroll.wav of FEAudio.awd, by their
        // numbers in it, which playSound takes.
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

        // Plays a front end sound by its number: sprintf("%d"), then the sound of that name
        // on the game's sound player (0x1489D0, 0x148BF0); Apt's StartSound callback, which
        // the game installs at gAptFuncs + 0x5C (cdecl).
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved playSound;
        // What playSound finds the game's sound player through, unchecked: this, then its
        // pointer at +0xD3C8, then that one's at +0x38 (0x11A610).
        FOUNDRY_API static GPointer<bjit::Address>::Resolved soundSystem;
        // The names loadSound keeps the numbers of, the game's own strings: "p_scroll",
        // "f_scroll" and "f_map" (0x113DE0).
        FOUNDRY_API static GPointer<GPointer<const char>>::Resolved soundNames;
        // Apt's LoadSound callback, which the game installs at gAptFuncs + 0x54: Apt hands it
        // each sound of a movie it loads, by the name a movie exports it by ("f_map.wav"),
        // and its number. It keeps the numbers of f_scroll, f_map and p_scroll, which the
        // front end's natives play, and returns the number (cdecl; the first argument is
        // unused). FreeSound does nothing, so the numbers stay.
        FOUNDRY_API static GFunction<std::uint32_t(std::uint32_t, std::uint32_t, GPointer<const char>)>::Resolved loadSound;
        // Sets the front end up and starts Apt: calls installAptFuncs, starts Apt's allocator
        // and calls AptInitialize. The front end in EDI.
        FOUNDRY_API static GPointer<void>::Resolved startApt;
        // Frees the movie slots, then AptShutdown and Apt's allocator. The front end in EBX.
        FOUNDRY_API static GPointer<void>::Resolved stopApt;
        // Registers a native ActionScript calls by name: the name in ECX, the function
        // pushed.
        FOUNDRY_API static GPointer<void>::Resolved registerNative;
        // Natives the page groups register by these names (registerNative), which the front
        // end's update runs as a page's script asks (0x112F85): each takes the call's three
        // parameters, FrontEnd::Parameters (cdecl).
        //
        // Has the boot's profile check run, PRESS START's action on Xbox (registered at
        // 0x121117).
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved StartBootCheckProfile;
        // The options' Back (optionsmenuxbox's SelectBack): where the settings changed,
        // starts saving them to the profile; otherwise has the front end go back at once
        // (registered beside StartBootCheckProfile).
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved StartAutosaveSettings;
        // With "0", has the front end take the next start press of any controller as the
        // player's (FrontEnd::WaitingForStart, 0x11A807); registered at 0x11A858.
        FOUNDRY_API static GFunction<void(GPointer<const char>)>::Resolved ListenForPlayer;
        // Binds a value to an extern variable's name hash in the front end's table: the front
        // end in EDI, the hash in ESI, the value pushed.
        FOUNDRY_API static GPointer<void>::Resolved bindVariable;
        // The movie named as the name in EAX says, its path and its PS2 names as the Xbox's
        // taken, in the containers the front end has loaded, or null (stdcall: the name in
        // EAX, in title memory).
        FOUNDRY_API static GFunction<GPointer<const foundry::fixes::layout::ContainerEntry>(InRegister<bjit::Register::EAX, GPointer<const char>>, GPointer<foundry::fixes::layout::FrontEnd>)>::Resolved findMovie;
        // Copies the page to the previous page.
        FOUNDRY_API static GPointer<void>::Resolved rememberPage;
        // "Empty", the movie with nothing in it that the front end loads between pages.
        FOUNDRY_API static GPointer<const char>::Resolved emptyMovie;
    };

    // The game state the front end runs in. Its enter registers the natives that start the
    // game and enters each of its page groups; see docs/apt.md.
    struct FrontEndState
    {
        FOUNDRY_API static GPointer<void>::Resolved enter;
        FOUNDRY_API static GPointer<void>::Resolved update;
        FOUNDRY_API static GPointer<void>::Resolved leave;
    };

    // The game's 2D drawing.
    struct Draw2D
    {
        // The texture of each stage the 2D drawing asks for, 0 for none, bound when it next
        // draws; the first is the batch's.
        FOUNDRY_API static GPointer<bjit::Address>::Resolved material;
        // The texture of each stage applyMaterial last bound. Where material holds the same,
        // the stage keeps what D3DDevice_SetTexture bound since, which other drawing calls
        // directly.
        FOUNDRY_API static GPointer<bjit::Address>::Resolved appliedTextures;
        // The material applyMaterial last set.
        FOUNDRY_API static GPointer<bjit::Address>::Resolved appliedMaterial;
        // The font its text draws in, which the game sets at 0xC0400.
        FOUNDRY_API static GPointer<GPointer<foundry::ui::Font>>::Resolved textFont;
        // The game's texture stage states, which applyMaterial sets on the device where they
        // changed, as its render states: by state and stage, [state * 4 + stage], the
        // Xbox's D3DTSS numbers, ADDRESSU 0 and ADDRESSV 1; whether each changed, at the same
        // index; and the states that changed on each stage, [stage + change * 4], their count
        // in stageStateChangeCount[stage]. Apt's mesh drawing sets them so (0xD5050).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved stageStates;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved stageStateChanged;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved stageStateChanges;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved stageStateChangeCount;
        // The game's render states, as its texture stage states: by the Xbox's D3DRS
        // numbers, ZFUNC 0x39, ZWRITEENABLE 0x40 and COLORWRITEENABLE 0x43 among them;
        // whether each changed; and the states that changed, their count in
        // renderStateChangeCount. Apt's masks set them so (0xD4CB0 to 0xD4E40).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved renderStates;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved renderStateChanged;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved renderStateChanges;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved renderStateChangeCount;

        FOUNDRY_API static GFunction<void()>::Resolved begin;
        // Queues text, UTF-16 and ended by a zero, in a font at x and y in the viewport's
        // pixels, size pixels high, in a colour: red, green, blue and alpha.
        FOUNDRY_API static GFunction<void(GPointer<const foundry::ui::Font>, GPointer<const char16_t>, float, float, float, GPointer<const std::array<float, 4>>)>::Resolved text;
        FOUNDRY_API static GFunction<void()>::Resolved end;
        // Sets the 2D drawing's textures from its material.
        FOUNDRY_API static GFunction<void()>::Resolved applyMaterial;
        // A HUD list's item: a solid rectangle, {x, y, width, height} then its colour, as the
        // title's fade over the whole screen is.
        FOUNDRY_API static GFunction<void(GPointer<const float>)>::Resolved solidRectangle;
    };

    // The batch the 2D drawing queues its shapes in. Each shape's points are in EAX, each
    // {x, y}; the arguments are an offset, the count and the texture coordinates.
    struct Batch2D
    {
        // The vertices it holds, 0 while it holds none.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved vertexCount;
        // Its vertices, draw2d::BatchCapacity of them.
        FOUNDRY_API static GPointer<foundry::interface::draw2d::BatchVertex>::Resolved vertices;
        // The depth its vertices are drawn at, which the flush hands the vertex shader with
        // its other constants (0x2F3650): Apt's masks draw at one depth and test what they
        // clip against it (0xDA3A0).
        FOUNDRY_API static GPointer<float>::Resolved depth;
        // How its vertices make triangles: draw2d::BatchQuads or draw2d::BatchStrip.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved primitive;
        // Draws what the batch holds.
        FOUNDRY_API static GFunction<void()>::Resolved flush;
        // Count pairs of corners.
        FOUNDRY_API static GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved solidRectangles;
        // A strip of count points.
        FOUNDRY_API static GFunction<void(InRegister<bjit::Register::EAX, GPointer<const float>>, InRegister<bjit::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved texturedStrip;
        // Count pairs of corners.
        FOUNDRY_API static GFunction<void(InRegister<bjit::Register::EAX, GPointer<const float>>, InRegister<bjit::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved texturedRectangles;
    };

    struct PlayerHUD
    {
        // Where each anchor its components are placed by sits.
        FOUNDRY_API static GPointer<foundry::interface::layout::HUDAnchor>::Resolved anchors;
        // The height of a frame placed at the middle anchors.
        FOUNDRY_API static GPointer<float>::Resolved middleHeight;
    };

    struct HUDList
    {
        // Draws a HUD's items, the list in ECX.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved draw;
    };

    struct Pickups
    {
        // The positions and texture coordinates the pickups' lines are drawn with.
        FOUNDRY_API static GPointer<std::array<float, 2>>::Resolved positions;
        FOUNDRY_API static GPointer<float>::Resolved coordinates;
        // The text the HUD shows for the buttons of the pickups' four actions.
        FOUNDRY_API static GPointer<std::array<GPointer<const char>, 4>>::Resolved prompts;
        // Lays out a pickup's line, the run's font and text at its start: whether it did.
        FOUNDRY_API static GFunction<std::int32_t(std::uint32_t, std::uint32_t)>::Resolved layOutLine;
    };

    struct SoundStreams
    {
        // Reads the streams' names and posts their disc jobs.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved service;
        // The disc jobs' callbacks: a close's clears the slot's open and closing states, a
        // read's its reading state. Their signatures are not known yet.
        FOUNDRY_API static GPointer<void>::Resolved closed;
        FOUNDRY_API static GPointer<void>::Resolved readFinished;
    };

    // The front end's films; their signatures are not known yet.
    struct Movie
    {
        // Loads one of the front end's Flash movies, the movie in EAX.
        FOUNDRY_API static GPointer<void>::Resolved load;
    };

    struct MoviePlayer
    {
        // Makes the path of the film the player in ESI is to play.
        FOUNDRY_API static GPointer<void>::Resolved preparePath;
    };

    struct MovieStream
    {
        // Opens a film's file for its decoder.
        FOUNDRY_API static GPointer<void>::Resolved open;
    };

    // The XDK's Direct3D, where bRunner leaves it as the title's code.
    struct D3DDevice
    {
        // D3DDevice_SetTexture(stage, texture).
        FOUNDRY_API static GFunction<void(std::uint32_t, bjit::Address)>::Resolved SetTexture;
    };

    struct WeaponInstance
    {
        FOUNDRY_API static GFunction<void(GPointer<foundry::fixes::layout::WeaponInstance>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t)>::Resolved updateFire;
    };

    struct AnimationController
    {
        FOUNDRY_API static GFunction<void(GPointer<foundry::fixes::layout::AnimationController>)>::Resolved update;
    };

    struct StringTable
    {
        // The game's, in the language shown.
        FOUNDRY_API static GPointer<bjit::Address>::Resolved current;
        // The 256 words string IDs hash by, which the game's hash of a name (0xBF2A0, which
        // the lookup by name at 0x1F3AC0 calls) reads at 0xBF2BD.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved hashTable;
        // The string with an ID in the language shown, or null; the table in ECX.
        FOUNDRY_API static GFunction<GPointer<const char>(InRegister<bjit::Register::ECX, bjit::Address>, std::uint32_t)>::Resolved lookup;
    };

    // The front end's confirmation, as quitting asks it.
    struct ConfirmWarning
    {
        // Its title's and its body's text bindings, which SetupConfirmWarning sets
        // (0x11A6A3, 0x11A6BA).
        FOUNDRY_API static GPointer<void>::Resolved title;
        FOUNDRY_API static GPointer<void>::Resolved body;
        // Sets one of its texts, with the text binding in EAX and the text in EBX, as
        // SetupConfirmWarning (0x11A660) does.
        FOUNDRY_API static GFunction<void()>::Resolved setText;
    };

    // EA's Apt, the front end's Flash player, by Apt's own names where Castaway's Apt has
    // them.
    struct AptActionInterpreter
    {
        // (this, context, global, lookInFunctionScope, member), the value in EAX and the
        // EAStringC name in EDX.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::Register::EAX, GPointer<foundry::apt::Value>>, InRegister<bjit::Register::EDX, GPointer<const foundry::apt::EAString>>, GPointer<foundry::apt::ActionInterpreter>, GPointer<foundry::apt::Value>, std::int32_t, std::int32_t, std::int32_t)>::Resolved setVariable;
        // (context, with, name, global, lookInFunctionScope, member), the interpreter in ECX.
        FOUNDRY_API static GFunction<GPointer<foundry::apt::Value>(InRegister<bjit::Register::ECX, GPointer<foundry::apt::ActionInterpreter>>, GPointer<foundry::apt::Value>, GPointer<foundry::apt::Value>, GPointer<const foundry::apt::EAString>, std::int32_t, std::int32_t, std::int32_t)>::Resolved getVariable;
    };

    struct EAStringC
    {
        // The buffer of every empty string, which also marks a free item in a NativeHash.
        FOUNDRY_API static GPointer<foundry::apt::StringData>::Resolved s_EmptyInternalData;
    };

    struct AptString
    {
        FOUNDRY_API static GFunction<GPointer<foundry::apt::String>(GPointer<const char>)>::Resolved Create;
    };

    struct AptAnimationPoolData
    {
        // Runs the actions queued in the pool's action queue.
        FOUNDRY_API static GFunction<void(GPointer<foundry::apt::AnimationPool>)>::Resolved runActions;
    };

    struct AptCIH
    {
        // The bounds of the clip in ECX, as drawn in its parent's space, into the four
        // floats at EAX: left, top, right and bottom.
        FOUNDRY_API static GFunction<void(InRegister<bjit::Register::EAX, GPointer<foundry::apt::Bounds>>, InRegister<bjit::Register::ECX, GPointer<foundry::apt::CIH>>)>::Resolved measureBounds;
    };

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
    FOUNDRY_API extern GFunction<void(InRegister<bjit::Register::EAX, GPointer<const char>>, GPointer<const char>, GPointer<char>, std::int32_t)>::Resolved AptCallFunction;
    // As AptCallFunction, with count AptValue* after it.
    FOUNDRY_API extern GFunction<void(InRegister<bjit::Register::EAX, GPointer<const char>>, GPointer<const char>, GPointer<char>, std::int32_t)>::Resolved AptCallFunctionWithValues;
    // (path, text): sets the variable at path from level 0 to text.
    FOUNDRY_API extern GFunction<void(GPointer<const char>, GPointer<const char>)>::Resolved AptSetVariable;
    // Castaway's _AptGetAnimationAtLevel: the movie at the level in EAX.
    FOUNDRY_API extern GFunction<GPointer<foundry::apt::CIH>(InRegister<bjit::Register::EAX, std::uint32_t>)>::Resolved AptGetAnimationAtLevel;
    // Advances the movies by milliseconds, running each frame their timelines reach.
    FOUNDRY_API extern GFunction<void(std::uint32_t)>::Resolved AptAdvance;
    // (levels, a, b): draws the movies, the pool's display list in ECX.
    FOUNDRY_API extern GFunction<void(std::uint32_t, std::uint32_t)>::Resolved AptDisplay;

    // Every symbol above, for the runtime to find as it starts.
    FOUNDRY_API std::span<foundry::detail::ResolvedAddress* const> symbols() noexcept;
}
