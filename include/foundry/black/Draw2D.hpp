#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>

#include <array>
#include <cstdint>

/// @file
/// BLACK's 2D drawing and the batch it queues its shapes in (USA default.xbe).

namespace black
{
    /// Layer settings maintained by BLACK's 2D primitive writers.
    /// @note USA 0xD99A0 initializes the mapping and selection indices. The depth mask routines
    /// at 0xD4CB0, 0xD4D50 and 0xD4DE0 independently control colour, depth writes and comparison.
    struct InterfaceState
    {
        std::array<float, 4> Projection;         ///< Scale from logical pixels to clip coordinates.
        std::array<float, 2> Origin;             ///< Logical viewport origin.
        float Depth;                             ///< Current layer in 24-bit depth units.
        foundry::Padding<4> Unknown1C;           ///< End of the second constant.
        std::uint8_t DepthWrite;                 ///< Replace depth with the layer value.
        foundry::Padding<0x44 - 0x21> Unknown21; ///< Blend tables.
        std::uint32_t Addressing;                ///< Pair of UV address modes selected at 0xD5050.
        foundry::Padding<0x80 - 0x48> Unknown48; ///< Sampler and blend tables.
        std::uint32_t Blend;                     ///< Colour composition selected at 0xD5190.
        std::uint32_t Clip;                      ///< Scissor mode set by 0xD4F10 and cleared by 0x21241.
        std::uint32_t Filtering;                 ///< Sampler selected at 0xD50F0.
        foundry::Padding<0xBC - 0x8C> Unknown8C; ///< Sampler table, resource and viewport.
        std::uint8_t DepthTest;                  ///< Compare against the current mask.
        foundry::Padding<7> UnknownBD;           ///< Alignment and queued vertex count.
        std::uint8_t ColourWrite;                ///< Whether this is a visible layer.
        foundry::Padding<3> UnknownC5;           ///< End alignment.
    };

    static_assert(sizeof(InterfaceState) == 0xC8 && offsetof(InterfaceState, Origin) == 0x10 && offsetof(InterfaceState, Depth) == 0x18 && offsetof(InterfaceState, DepthWrite) == 0x20 && offsetof(InterfaceState, Addressing) == 0x44);
    static_assert(offsetof(InterfaceState, Blend) == 0x80 && offsetof(InterfaceState, Clip) == 0x84 && offsetof(InterfaceState, Filtering) == 0x88 && offsetof(InterfaceState, DepthTest) == 0xBC && offsetof(InterfaceState, ColourWrite) == 0xC4);

    /// The game's 2D drawing.
    struct Draw2D
    {
        /// Current layer constants and selectors.
        FOUNDRY_API static GPointer<InterfaceState>::Resolved State;
        /// Rebind the 2D material after an intervening movie or mesh draw.
        FOUNDRY_API static GFunction<void()>::Resolved Restore;
        /// A selection in ESI flushes the preceding batch on a change.
        using Select = GFunction<void(InRegister<bjit::guest::Register::ESI, std::uint32_t>)>;
        FOUNDRY_API static Select::Resolved SetAddressing; ///< Choose horizontal and vertical tiling.
        FOUNDRY_API static Select::Resolved SetFiltering;  ///< Choose linear or point sampling.
        FOUNDRY_API static Select::Resolved SetBlend;      ///< Choose the layer's blend operation.
        FOUNDRY_API static Select::Resolved SetPrimitive;  ///< Choose vertex grouping and shading.
        /// The texture of each stage the 2D drawing asks for, 0 for none, bound when it next draws; the first is
        /// the batch's.
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved Material;
        /// The texture of each stage ApplyMaterial last bound. Where material holds the same, the stage keeps
        /// what D3DDevice_SetTexture bound since, which other drawing calls directly.
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved AppliedTextures;
        /// The material ApplyMaterial last set.
        FOUNDRY_API static GPointer<bjit::guest::Address>::Resolved AppliedMaterial;
        /// Current bitmap font.
        ///
        /// @note The font its text draws in, which the game sets at 0xC0400.
        FOUNDRY_API static GPointer<GPointer<Font>>::Resolved TextFont;
        /// Pending texture stage settings for ApplyMaterial.
        ///
        /// @note The game's texture stage states, which ApplyMaterial sets on the device where they changed, as
        ///       its render states: by state and stage, [state * 4 + stage], the Xbox's D3DTSS numbers, ADDRESSU
        ///       0 and ADDRESSV 1; whether each changed, at the same index; and the states that changed on each
        ///       stage, [stage + change * 4], their count in StageStateChangeCount[stage]. Apt's mesh drawing
        ///       sets them so (0xD5050).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved StageStates;
        /// Dirty flags indexed like StageStates.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved StageStateChanged;
        /// Pending state numbers indexed by stage plus four times the change index.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved StageStateChanges;
        /// Number of pending changes per stage.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved StageStateChangeCount;
        /// Pending device render settings.
        ///
        /// @note The game's render states, as its texture stage states: by the Xbox's D3DRS numbers, ZFUNC 0x39,
        ///       ZWRITEENABLE 0x40 and COLORWRITEENABLE 0x43 among them; whether each changed; and the states
        ///       that changed, their count in RenderStateChangeCount. Apt's masks set them so (0xD4CB0 to
        ///       0xD4E40).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved RenderStates;
        /// Dirty flags indexed by Xbox render state number.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved RenderStateChanged;
        /// Indices of the states awaiting ApplyMaterial.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved RenderStateChanges;
        /// Number of pending entries in RenderStateChanges.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved RenderStateChangeCount;

        FOUNDRY_API static GFunction<void()>::Resolved Begin; ///< Enters the game's 2D pass for the HUD or front end.
        /// Queues text, UTF-16 and ended by a zero, in a font at x and y in the viewport's pixels, size pixels
        /// high, in a colour: red, green, blue and alpha.
        FOUNDRY_API static GFunction<void(GPointer<const Font>, GPointer<const char16_t>, float, float, float, GPointer<const std::array<float, 4>>)>::Resolved Text;
        FOUNDRY_API static GFunction<void()>::Resolved End; ///< Closes the current 2D pass after the final flush.
        /// Sets the 2D drawing's textures from its material.
        FOUNDRY_API static GFunction<void()>::Resolved ApplyMaterial;
        /// A HUD list's item: a solid rectangle, {x, y, width, height} then its colour, as the title's fade over
        /// the whole screen is.
        FOUNDRY_API static GFunction<void(GPointer<const float>)>::Resolved SolidRectangle;
        /// Clips what it draws next to the screen from the corner in ECX to the one in EAX, each {x, y} in the
        /// viewport's pixels, as whole pixels: the scissor D3DDevice_SetScissors sets, after drawing what the
        /// batch holds.
        ///
        /// @note A HUD list's entry clips its items so (0x21213), which may draw past their frames.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const std::array<float, 2>>>, InRegister<bjit::guest::Register::ECX, GPointer<const std::array<float, 2>>>)>::Resolved Clip;
        /// State of the current scissor.
        ///
        /// @note What clips the 2D drawing: ClipNone, ClipRectangle where Clip set its scissor, or ClipEmpty
        ///       where its rectangle held no pixel and the drawing draws nothing (0xD5002, 0xD5017, 0x21241).
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved Clipping;
        static constexpr std::uint32_t ClipNone = 0;      ///< Drawing is unrestricted by a 2D scissor.
        static constexpr std::uint32_t ClipRectangle = 1; ///< Drawing is limited to the current rectangle.
        /// Suppress drawing until a nonempty clip is set or clipping ends.
        static constexpr std::uint32_t ClipEmpty = 2;
    };

    /// The batch the 2D drawing queues its shapes in. Each shape's points are in EAX, each {x, y}; the arguments
    /// are an offset, the count and the texture coordinates.
    struct Batch2D
    {
        /// The vertices it holds.
        static constexpr std::uint32_t Capacity = 256;
        /// How primitive makes triangles of its vertices: by quads or a strip.
        static constexpr std::uint32_t Quads = 1;
        static constexpr std::uint32_t Strip = 3; ///< Connect successive vertices into a triangle strip.

        /// One position and its attributes in the game's batch.
        struct Vertex
        {
            float X,                ///< Horizontal position in viewport pixels.
                Y,                  ///< Vertical position in viewport pixels.
                U,                  ///< Horizontal texture coordinate.
                V;                  ///< Vertical texture coordinate.
            std::uint32_t Colour;   ///< Packed tint for this vertex.
            std::uint32_t Reserved; ///< Additional word kept by the game.
        };

        /// The vertices it holds, 0 while it holds none.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved VertexCount;
        /// Its vertices, Capacity of them.
        FOUNDRY_API static GPointer<Vertex>::Resolved Vertices;
        /// Depth supplied to the vertex shader for this batch.
        ///
        /// @note The depth its vertices are drawn at, which the flush hands the vertex shader with its other
        ///       constants (0x2F3650): Apt's masks draw at one depth and test what they clip against it
        ///       (0xDA3A0).
        FOUNDRY_API static GPointer<float>::Resolved Depth;
        /// How its vertices make triangles: Quads or Strip.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved Primitive;
        /// Draws what the batch holds.
        FOUNDRY_API static GFunction<void()>::Resolved Flush;
        /// Queues solid rectangles from count pairs of opposite corners.
        FOUNDRY_API static GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved SolidRectangles;
        /// A strip of count points.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const float>>, InRegister<bjit::guest::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved TexturedStrip;
        /// Queues textured rectangles from count pairs of opposite corners and their UVs.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const float>>, InRegister<bjit::guest::Register::ECX, GPointer<const float>>, GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>::Resolved TexturedRectangles;
    };

    static_assert(sizeof(Batch2D::Vertex) == 24);
}
