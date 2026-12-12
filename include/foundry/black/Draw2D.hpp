#pragma once

#include <foundry/black/Black.hpp>

#include <array>
#include <cstdint>

// BLACK's 2D drawing and the batch it queues its shapes in (USA default.xbe).
namespace black
{
    // The game's 2D drawing.
    struct Draw2D
    {
        // The texture of each stage the 2D drawing asks for, 0 for none, bound when it next
        // draws; the first is the batch's.
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved material;
        // The texture of each stage applyMaterial last bound. Where material holds the same,
        // the stage keeps what D3DDevice_SetTexture bound since, which other drawing calls
        // directly.
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved appliedTextures;
        // The material applyMaterial last set.
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved appliedMaterial;
        // The font its text draws in, which the game sets at 0xC0400.
        FOUNDRY_API static GPointer<GPointer<Font>>::Resolved textFont;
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
        FOUNDRY_API static GFunction<void(GPointer<const Font>, GPointer<const char16_t>, float, float, float, GPointer<const std::array<float, 4>>)>::Resolved text;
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
        // The vertices it holds.
        static constexpr std::uint32_t Capacity = 256;
        // How primitive makes triangles of its vertices: by quads or a strip.
        static constexpr std::uint32_t Quads = 1;
        static constexpr std::uint32_t Strip = 3;

        struct Vertex
        {
            float X, Y, U, V;
            std::uint32_t Colour;
            std::uint32_t Reserved;
        };

        // The vertices it holds, 0 while it holds none.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved vertexCount;
        // Its vertices, Capacity of them.
        FOUNDRY_API static GPointer<Vertex>::Resolved vertices;
        // The depth its vertices are drawn at, which the flush hands the vertex shader with
        // its other constants (0x2F3650): Apt's masks draw at one depth and test what they
        // clip against it (0xDA3A0).
        FOUNDRY_API static GPointer<float>::Resolved depth;
        // How its vertices make triangles: Quads or Strip.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved primitive;
        // Draws what the batch holds.
        FOUNDRY_API static GFunction<void()>::Resolved flush;
        // Count pairs of corners.
        FOUNDRY_API static GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved solidRectangles;
        // A strip of count points.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const float>>, InRegister<bjit::guest::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved texturedStrip;
        // Count pairs of corners.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const float>>, InRegister<bjit::guest::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved texturedRectangles;
    };

    static_assert(sizeof(Batch2D::Vertex) == 24);
}
