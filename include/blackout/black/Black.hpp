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
    struct Value;
}

namespace blackout::fixes::layout
{
    struct AnimationController;
    struct WeaponInstance;
}

namespace blackout::ui
{
    struct Font;
}

// The game's functions the runtime has inventoried, each at its place in the USA release
// with the code that shows it is there (src/black/Black.cpp), by the game's own names where
// they are known and otherwise named for what they do. The runtime finds them as it starts;
// each is null where the release being run differs. Every one is also named in the symbol
// table by its name here, as "FrontEnd::draw", for mods that look the game up by name.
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

    struct FrontEnd
    {
        // Draws the front end over the frame: its films' surface, then Apt's movies through
        // AptDisplay, within Draw2D's begin and end. The front end in EDI.
        BLACKOUT_API static GFunction<void()>::Resolved draw;
        // Makes the front end's text again, on its player.
        BLACKOUT_API static GFunction<void()>::Resolved rebuildText;
    };

    // The game's 2D drawing.
    struct Draw2D
    {
        BLACKOUT_API static GFunction<void()>::Resolved begin;
        // Queues text, UTF-16 and ended by a zero, in a font at x and y in the viewport's
        // pixels, size pixels high, in a colour: red, green, blue and alpha.
        BLACKOUT_API static GFunction<void(GPointer<const blackout::ui::Font>, GPointer<const char16_t>, float, float, float, GPointer<const std::array<float, 4>>)>::Resolved text;
        BLACKOUT_API static GFunction<void()>::Resolved end;
        // Sets the 2D drawing's textures from its material.
        BLACKOUT_API static GFunction<void()>::Resolved applyMaterial;
        // A HUD list's item: a solid rectangle, {x, y, width, height} then its colour.
        BLACKOUT_API static GFunction<void(GPointer<const float>)>::Resolved solidRectangle;
    };

    // The batch the 2D drawing queues its shapes in. Each shape's points are in EAX, each
    // {x, y}; the arguments are an offset, the count and the texture coordinates.
    struct Batch2D
    {
        // Draws what the batch holds.
        BLACKOUT_API static GFunction<void()>::Resolved flush;
        // Count pairs of corners.
        BLACKOUT_API static GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved solidRectangles;
        // A strip of count points.
        BLACKOUT_API static GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved texturedStrip;
        // Count pairs of corners.
        BLACKOUT_API static GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved texturedRectangles;
    };

    struct HUDList
    {
        // Draws a HUD's items, the list in ECX.
        BLACKOUT_API static GFunction<void(std::uint32_t)>::Resolved draw;
    };

    struct Pickups
    {
        // Lays out a pickup's line, the run's font and text at its start: whether it did.
        BLACKOUT_API static GFunction<std::int32_t(std::uint32_t, std::uint32_t)>::Resolved layOutLine;
    };

    struct SoundStreams
    {
        // Reads the streams' names and posts their disc jobs.
        BLACKOUT_API static GFunction<void(std::uint32_t)>::Resolved service;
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

    struct World
    {
        // Waits for the world's loader at the end of each frame; its argument is not known.
        BLACKOUT_API static GFunction<void(std::uint32_t)>::Resolved waitForLoader;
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
        // The string with an ID in the language shown, or null; the table in ECX.
        BLACKOUT_API static GFunction<GPointer<const char>(std::uint32_t)>::Resolved lookup;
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
