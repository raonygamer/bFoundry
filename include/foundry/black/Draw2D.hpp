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
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved Material;
        // The texture of each stage ApplyMaterial last bound. Where material holds the same,
        // the stage keeps what D3DDevice_SetTexture bound since, which other drawing calls
        // directly.
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved AppliedTextures;
        // The material ApplyMaterial last set.
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved AppliedMaterial;
        // The font its text draws in, which the game sets at 0xC0400.
        FOUNDRY_API static GPointer<GPointer<Font>>::Resolved TextFont;
        // The game's texture stage states, which ApplyMaterial sets on the device where they
        // changed, as its render states: by state and stage, [state * 4 + stage], the
        // Xbox's D3DTSS numbers, ADDRESSU 0 and ADDRESSV 1; whether each changed, at the same
        // index; and the states that changed on each stage, [stage + change * 4], their count
        // in StageStateChangeCount[stage]. Apt's mesh drawing sets them so (0xD5050).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved StageStates;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved StageStateChanged;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved StageStateChanges;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved StageStateChangeCount;
        // The game's render states, as its texture stage states: by the Xbox's D3DRS
        // numbers, ZFUNC 0x39, ZWRITEENABLE 0x40 and COLORWRITEENABLE 0x43 among them;
        // whether each changed; and the states that changed, their count in
        // RenderStateChangeCount. Apt's masks set them so (0xD4CB0 to 0xD4E40).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved RenderStates;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved RenderStateChanged;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved RenderStateChanges;
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved RenderStateChangeCount;

        FOUNDRY_API static GFunction<void()>::Resolved Begin;
        // Queues text, UTF-16 and ended by a zero, in a font at x and y in the viewport's
        // pixels, size pixels high, in a colour: red, green, blue and alpha.
        FOUNDRY_API static GFunction<void(GPointer<const Font>, GPointer<const char16_t>, float, float, float, GPointer<const std::array<float, 4>>)>::Resolved Text;
        FOUNDRY_API static GFunction<void()>::Resolved End;
        // Sets the 2D drawing's textures from its material.
        FOUNDRY_API static GFunction<void()>::Resolved ApplyMaterial;
        // A HUD list's item: a solid rectangle, {x, y, width, height} then its colour, as the
        // title's fade over the whole screen is.
        FOUNDRY_API static GFunction<void(GPointer<const float>)>::Resolved SolidRectangle;
        // Clips what it draws next to the screen from the corner in ECX to the one in EAX, each
        // {x, y} in the viewport's pixels, as whole pixels: the scissor D3DDevice_SetScissors
        // sets, after drawing what the batch holds. A HUD list's entry clips its items so
        // (0x21213), which may draw past their frames.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const std::array<float, 2>>>, InRegister<bjit::guest::Register::ECX, GPointer<const std::array<float, 2>>>)>::Resolved Clip;
        // What clips the 2D drawing: ClipNone, ClipRectangle where Clip set its scissor, or
        // ClipEmpty where its rectangle held no pixel and the drawing draws nothing (0xD5002,
        // 0xD5017, 0x21241).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved Clipping;
        static constexpr std::uint32_t ClipNone = 0;
        static constexpr std::uint32_t ClipRectangle = 1;
        static constexpr std::uint32_t ClipEmpty = 2;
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
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved VertexCount;
        // Its vertices, Capacity of them.
        FOUNDRY_API static GPointer<Vertex>::Resolved Vertices;
        // The depth its vertices are drawn at, which the flush hands the vertex shader with
        // its other constants (0x2F3650): Apt's masks draw at one depth and test what they
        // clip against it (0xDA3A0).
        FOUNDRY_API static GPointer<float>::Resolved Depth;
        // How its vertices make triangles: Quads or Strip.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved Primitive;
        // Draws what the batch holds.
        FOUNDRY_API static GFunction<void()>::Resolved Flush;
        // Count pairs of corners.
        FOUNDRY_API static GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved SolidRectangles;
        // A strip of count points.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const float>>, InRegister<bjit::guest::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved TexturedStrip;
        // Count pairs of corners.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const float>>, InRegister<bjit::guest::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved TexturedRectangles;
    };

    static_assert(sizeof(Batch2D::Vertex) == 24);
}
