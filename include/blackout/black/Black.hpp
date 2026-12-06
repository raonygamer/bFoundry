#pragma once

#include <blackout/Export.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/GPointer.hpp>

#include <array>
#include <cstdint>
#include <span>

namespace blackout::apt
{
    struct ActionInterpreter;
    struct AnimationPool;
    struct CIH;
    struct EAString;
    struct String;
    struct StringData;
    struct Value;
}

namespace blackout::fixes::layout
{
    struct AnimationController;
    struct FilmEntry;
    struct FrontEnd;
    struct Game;
    struct PhysicsSystem;
    struct WeaponInstance;
    struct World;
}

namespace blackout::interface::draw2d
{
    struct BatchVertex;
}

namespace blackout::interface::layout
{
    struct Display;
    struct HUDAnchor;
    struct Viewport;
}

namespace blackout::ui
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
    using blackout::GFunction;
    using blackout::GPointer;
    using blackout::SymbolKind;

    inline constexpr auto Cdecl = bjit::CallingConvention::Cdecl;
    inline constexpr auto Stdcall = bjit::CallingConvention::Stdcall;

    // The game's own heap, through its C runtime, which takes its own lock.
    struct Allocator
    {
        BLACKOUT_API static GFunction<GPointer<void>(std::uint32_t)>::Resolved malloc;
        BLACKOUT_API static GFunction<GPointer<void>(GPointer<void>, std::uint32_t)>::Resolved realloc;
        BLACKOUT_API static GFunction<void(GPointer<void>)>::Resolved free;
    };

    // The game: its clock, its state, its options and its fonts.
    struct Game
    {
        BLACKOUT_API static GPointer<GPointer<blackout::fixes::layout::Game>>::Resolved current;
    };

    // The level being played.
    struct World
    {
        // Null outside a level.
        BLACKOUT_API static GPointer<GPointer<blackout::fixes::layout::World>>::Resolved current;
        // Waits for the world's loader at the end of each frame; its argument is not known.
        BLACKOUT_API static GFunction<void(std::uint32_t)>::Resolved waitForLoader;
    };

    struct GameTimer
    {
        // The frames shown, which a clock's update compares with the last it saw (0xBE3F3).
        BLACKOUT_API static GPointer<std::uint32_t>::Resolved frame;
        // The seconds of a step at the console's frame rate: a thirtieth.
        BLACKOUT_API static GPointer<float>::Resolved retailStep;
    };

    struct PhysicsSystem
    {
        BLACKOUT_API static GPointer<GPointer<blackout::fixes::layout::PhysicsSystem>>::Resolved current;
    };

    // The TV's shape, and the views and the 2D stage set up for it.
    struct Display
    {
        // Read by the view setup at 0x15A960.
        BLACKOUT_API static GPointer<GPointer<blackout::interface::layout::Display>>::Resolved current;
        // The viewport the game draws into, in pixels of its 640 by 480 frame.
        BLACKOUT_API static GPointer<blackout::interface::layout::Viewport>::Resolved viewport;
        // How far the Flash stage reaches past each side of 640 at the display's aspect:
        // 106.67 = 320 × (16:9 ÷ 4:3 − 1) for a widescreen TV, which the view setup reads.
        BLACKOUT_API static GPointer<float>::Resolved stageInset;
    };

    struct PictureSetup
    {
        // The brightness the picture setup's page reads back, from 0 to 100.
        BLACKOUT_API static GPointer<std::int32_t>::Resolved brightness;
    };

    // The language the game plays in.
    struct Language
    {
        // Its index.
        BLACKOUT_API static GPointer<std::uint32_t>::Resolved current;
        // The speech files' suffixes, by the language's index: "EN", "FR" and so on.
        BLACKOUT_API static GPointer<std::uint32_t>::Resolved speechSuffixes;
    };

    struct FrontEnd
    {
        // Null in a mission.
        BLACKOUT_API static GPointer<GPointer<blackout::fixes::layout::FrontEnd>>::Resolved current;
        // The films it plays, layout::FilmCount of them.
        BLACKOUT_API static GPointer<blackout::fixes::layout::FilmEntry>::Resolved films;
        // Draws the front end over the frame: its films' surface, then Apt's movies through
        // AptDisplay, within Draw2D's begin and end. The front end in EDI.
        BLACKOUT_API static GFunction<void()>::Resolved draw;
        // Makes the front end's text again, on its player.
        BLACKOUT_API static GFunction<void()>::Resolved rebuildText;
    };

    // The game's 2D drawing.
    struct Draw2D
    {
        // The texture of each stage the 2D drawing asks for, 0 for none, bound when it next
        // draws; the first is the batch's.
        BLACKOUT_API static GPointer<bjit::Address>::Resolved material;
        // The texture of each stage applyMaterial last bound. Where material holds the same,
        // the stage keeps what D3DDevice_SetTexture bound since, which other drawing calls
        // directly.
        BLACKOUT_API static GPointer<bjit::Address>::Resolved appliedTextures;
        // The material applyMaterial last set.
        BLACKOUT_API static GPointer<bjit::Address>::Resolved appliedMaterial;
        // The font its text draws in, which the game sets at 0xC0400.
        BLACKOUT_API static GPointer<GPointer<blackout::ui::Font>>::Resolved textFont;

        BLACKOUT_API static GFunction<void()>::Resolved begin;
        // Queues text, UTF-16 and ended by a zero, in a font at x and y in the viewport's
        // pixels, size pixels high, in a colour: red, green, blue and alpha.
        BLACKOUT_API static GFunction<void(GPointer<const blackout::ui::Font>, GPointer<const char16_t>, float, float, float, GPointer<const std::array<float, 4>>)>::Resolved text;
        BLACKOUT_API static GFunction<void()>::Resolved end;
        // Sets the 2D drawing's textures from its material.
        BLACKOUT_API static GFunction<void()>::Resolved applyMaterial;
        // A HUD list's item: a solid rectangle, {x, y, width, height} then its colour, as the
        // title's fade over the whole screen is.
        BLACKOUT_API static GFunction<void(GPointer<const float>)>::Resolved solidRectangle;
    };

    // The batch the 2D drawing queues its shapes in. Each shape's points are in EAX, each
    // {x, y}; the arguments are an offset, the count and the texture coordinates.
    struct Batch2D
    {
        // The vertices it holds, 0 while it holds none.
        BLACKOUT_API static GPointer<std::uint32_t>::Resolved vertexCount;
        // Its vertices, draw2d::BatchCapacity of them.
        BLACKOUT_API static GPointer<blackout::interface::draw2d::BatchVertex>::Resolved vertices;
        // How its vertices make triangles: draw2d::BatchQuads or draw2d::BatchStrip.
        BLACKOUT_API static GPointer<std::uint32_t>::Resolved primitive;
        // Draws what the batch holds.
        BLACKOUT_API static GFunction<void()>::Resolved flush;
        // Count pairs of corners.
        BLACKOUT_API static GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved solidRectangles;
        // A strip of count points.
        BLACKOUT_API static GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved texturedStrip;
        // Count pairs of corners.
        BLACKOUT_API static GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved texturedRectangles;
    };

    struct PlayerHUD
    {
        // Where each anchor its components are placed by sits.
        BLACKOUT_API static GPointer<blackout::interface::layout::HUDAnchor>::Resolved anchors;
        // The height of a frame placed at the middle anchors.
        BLACKOUT_API static GPointer<float>::Resolved middleHeight;
    };

    struct HUDList
    {
        // Draws a HUD's items, the list in ECX.
        BLACKOUT_API static GFunction<void(std::uint32_t)>::Resolved draw;
    };

    struct Pickups
    {
        // The positions and texture coordinates the pickups' lines are drawn with.
        BLACKOUT_API static GPointer<std::array<float, 2>>::Resolved positions;
        BLACKOUT_API static GPointer<float>::Resolved coordinates;
        // The text the HUD shows for the buttons of the pickups' four actions.
        BLACKOUT_API static GPointer<std::array<GPointer<const char>, 4>>::Resolved prompts;
        // Lays out a pickup's line, the run's font and text at its start: whether it did.
        BLACKOUT_API static GFunction<std::int32_t(std::uint32_t, std::uint32_t)>::Resolved layOutLine;
    };

    struct SoundStreams
    {
        // Reads the streams' names and posts their disc jobs.
        BLACKOUT_API static GFunction<void(std::uint32_t)>::Resolved service;
        // The disc jobs' callbacks: a close's clears the slot's open and closing states, a
        // read's its reading state. Their signatures are not known yet.
        BLACKOUT_API static GPointer<void>::Resolved closed;
        BLACKOUT_API static GPointer<void>::Resolved readFinished;
    };

    // The front end's films; their signatures are not known yet.
    struct Movie
    {
        // Loads one of the front end's Flash movies, the movie in EAX.
        BLACKOUT_API static GPointer<void>::Resolved load;
    };

    struct MoviePlayer
    {
        // Makes the path of the film the player in ESI is to play.
        BLACKOUT_API static GPointer<void>::Resolved preparePath;
    };

    struct MovieStream
    {
        // Opens a film's file for its decoder.
        BLACKOUT_API static GPointer<void>::Resolved open;
    };

    // The XDK's Direct3D, where bRunner leaves it as the title's code.
    struct D3DDevice
    {
        // D3DDevice_SetTexture(stage, texture).
        BLACKOUT_API static GFunction<void(std::uint32_t, bjit::Address)>::Resolved SetTexture;
    };

    struct WeaponInstance
    {
        BLACKOUT_API static GFunction<void(GPointer<blackout::fixes::layout::WeaponInstance>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t)>::Resolved updateFire;
    };

    struct AnimationController
    {
        BLACKOUT_API static GFunction<void(GPointer<blackout::fixes::layout::AnimationController>)>::Resolved update;
    };

    struct StringTable
    {
        // The game's, in the language shown.
        BLACKOUT_API static GPointer<bjit::Address>::Resolved current;
        // The 256 words string IDs hash by, which the game's hash of a name (0xBF2A0, which
        // the lookup by name at 0x1F3AC0 calls) reads at 0xBF2BD.
        BLACKOUT_API static GPointer<std::uint32_t>::Resolved hashTable;
        // The string with an ID in the language shown, or null; the table in ECX.
        BLACKOUT_API static GFunction<GPointer<const char>(std::uint32_t)>::Resolved lookup;
    };

    // The front end's confirmation, as quitting asks it.
    struct ConfirmWarning
    {
        // Its title's and its body's text bindings, which SetupConfirmWarning sets
        // (0x11A6A3, 0x11A6BA).
        BLACKOUT_API static GPointer<void>::Resolved title;
        BLACKOUT_API static GPointer<void>::Resolved body;
        // Sets one of its texts, with the text binding in EAX and the text in EBX, as
        // SetupConfirmWarning (0x11A660) does.
        BLACKOUT_API static GFunction<void()>::Resolved setText;
    };

    // EA's Apt, the front end's Flash player, by Apt's own names where Castaway's Apt has
    // them.
    struct AptActionInterpreter
    {
        // (this, context, global, lookInFunctionScope, member), the value in EAX and the
        // EAStringC name in EDX.
        BLACKOUT_API static GFunction<bool(GPointer<blackout::apt::ActionInterpreter>, GPointer<blackout::apt::Value>, std::int32_t, std::int32_t, std::int32_t)>::Resolved setVariable;
        // (context, with, name, global, lookInFunctionScope, member), the interpreter in ECX.
        BLACKOUT_API static GFunction<GPointer<blackout::apt::Value>(GPointer<blackout::apt::Value>, GPointer<blackout::apt::Value>, GPointer<const blackout::apt::EAString>, std::int32_t, std::int32_t, std::int32_t)>::Resolved getVariable;
    };

    struct EAStringC
    {
        // The buffer of every empty string, which also marks a free item in a NativeHash.
        BLACKOUT_API static GPointer<blackout::apt::StringData>::Resolved s_EmptyInternalData;
    };

    struct AptString
    {
        BLACKOUT_API static GFunction<GPointer<blackout::apt::String>(GPointer<const char>)>::Resolved Create;
    };

    struct AptAnimationPoolData
    {
        // Runs the actions queued in the pool's action queue.
        BLACKOUT_API static GFunction<void(GPointer<blackout::apt::AnimationPool>)>::Resolved runActions;
    };

    struct AptCIH
    {
        // The bounds of the clip in ECX, as drawn in its parent's space, into the four
        // floats at EAX: left, top, right and bottom.
        BLACKOUT_API static GFunction<void()>::Resolved measureBounds;
    };

    // The animation pool, which _AptGetAnimationAtLevel reads at 0x0F3E23.
    BLACKOUT_API extern GPointer<GPointer<blackout::apt::AnimationPool>>::Resolved gpPool;
    // The ActionScript machine, whose stack AptCallFunction pushes its arguments on
    // (0x1015E0).
    BLACKOUT_API extern GPointer<blackout::apt::ActionInterpreter>::Resolved gAptActionInterpreter;
    // One once Apt has loaded its movies and runs them.
    BLACKOUT_API extern GPointer<std::uint32_t>::Resolved aptReady;
    // Apt's clock, in milliseconds, at its last frame.
    BLACKOUT_API extern GPointer<std::uint32_t>::Resolved aptTick;

    // (method, result, count, ...): calls method of the target whose path is in EAX with
    // count texts after it, and copies its result into result where that is not null.
    BLACKOUT_API extern GFunction<void(GPointer<const char>, GPointer<char>, std::int32_t)>::Resolved AptCallFunction;
    // As AptCallFunction, with count AptValue* after it.
    BLACKOUT_API extern GFunction<void(GPointer<const char>, GPointer<char>, std::int32_t)>::Resolved AptCallFunctionWithValues;
    // (path, text): sets the variable at path from level 0 to text.
    BLACKOUT_API extern GFunction<void(GPointer<const char>, GPointer<const char>)>::Resolved AptSetVariable;
    // Castaway's _AptGetAnimationAtLevel: the movie at the level in EAX.
    BLACKOUT_API extern GFunction<GPointer<blackout::apt::CIH>()>::Resolved AptGetAnimationAtLevel;
    // Advances the movies by milliseconds, running each frame their timelines reach.
    BLACKOUT_API extern GFunction<void(std::uint32_t)>::Resolved AptAdvance;
    // (levels, a, b): draws the movies, the pool's display list in ECX.
    BLACKOUT_API extern GFunction<void(std::uint32_t, std::uint32_t)>::Resolved AptDisplay;

    // Every symbol above, for the runtime to find as it starts.
    BLACKOUT_API std::span<blackout::detail::ResolvedAddress* const> symbols() noexcept;
}
