#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/host/d3d/D3DLayout.hpp>

namespace black
{
    /// Part of a pixel program that RenderWare exposes to its material cache.
    /// @note USA 0x26BDC4 follows the pointer at +8 and reads the stage selection at +0xD8.
    struct PixelProgram
    {
        /// CPU-visible field read by the selection routine.
        struct Definition
        {
            foundry::Padding<0xD8> Unknown0; ///< Packed program.
            std::uint32_t Stages;            ///< Title texture stage selection.
        };

        foundry::Padding<8> Unknown0;    ///< Program header.
        GPointer<const Definition> Data; ///< Borrowed program definition.
    };

    static_assert(offsetof(PixelProgram, Data) == 8 && offsetof(PixelProgram::Definition, Stages) == 0xD8);

    /// RenderWare's cached API selections. The title queries these independently of any draw.
    /// @note USA 0x2DF30 sets the initial values. The getter at 0x2DFF0 switches on the RenderWare
    /// state number. 0x2F400 and 0x2F430 select the two programs at offsets 0x48 and 0x4C.
    struct RenderWareState
    {
        /// Select a vertex format or program for later queries at USA 0x2F420.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved SetVertexProgram;
        /// Select a pixel program and publish the stage selection at USA 0x2F44C.
        FOUNDRY_API static GFunction<void(GPointer<const black::PixelProgram>)>::Resolved SetPixelProgram;
        FOUNDRY_API static GFunction<void()>::Resolved Open;                                                   ///< Initialize the state cache after device creation.
        FOUNDRY_API static GPointer<RenderWareState>::Resolved Current;                                        ///< State returned by the game's getters.
        FOUNDRY_API static GPointer<const foundry::host::d3d::layout::PresentParameters>::Resolved Parameters; ///< Device request at USA 0x2B635.

        std::uint32_t DepthTest = 1;        ///< Depth comparison enabled.
        std::uint32_t DepthWrite = 1;       ///< Depth writes enabled.
        std::uint32_t StencilFail = 1;      ///< Keep on stencil failure.
        std::uint32_t StencilDepthFail = 1; ///< Keep on depth failure.
        std::uint32_t StencilPass = 1;      ///< Keep on stencil pass.
        std::uint32_t StencilFunction = 8;  ///< Always pass.
        std::uint32_t VertexAlpha = 0;      ///< Per-vertex alpha disabled.
        std::uint32_t TextureAlpha = 0;     ///< No alpha texture selected.
        std::uint32_t Cull = 2;             ///< Cull back faces.
        std::uint32_t FogType = 1;          ///< Linear fog.
        std::uint32_t Shade = 2;            ///< Gouraud shading.
        GPointer<void> Raster;              ///< Selected raster.
        std::uint32_t Filter = 2;           ///< Linear texture filtering.
        std::uint32_t AddressU = 1;         ///< Wrap horizontally.
        std::uint32_t AddressV = 1;         ///< Wrap vertically.
        std::uint32_t AddressW = 1;         ///< Wrap in depth.
        std::uint32_t SourceBlend = 5;      ///< Source alpha.
        std::uint32_t DestinationBlend = 6; ///< Inverse source alpha.
        std::uint32_t VertexProgram = 0;    ///< RenderWare vertex program identifier.
        std::uint32_t PixelProgram = 0;     ///< RenderWare pixel program identifier.
        std::uint32_t AlphaFunction = 5;    ///< Greater than the alpha reference.
        std::uint32_t AlphaTest = 1;        ///< Initial alpha comparison selection.
    };

    static_assert(sizeof(RenderWareState) == 0x58 && offsetof(RenderWareState, Raster) == 0x2C);
    static_assert(offsetof(RenderWareState, VertexProgram) == 0x48 && offsetof(RenderWareState, PixelProgram) == 0x4C);
}
