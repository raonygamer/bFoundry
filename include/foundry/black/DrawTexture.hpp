#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/host/d3d/D3DLayout.hpp>

#include <cstddef>

namespace black
{
    /// XDK palette resource embedded in a title texture allocation.
    /// @note USA 0x0B2B62 passes the selected resource to 0x26B530. Veblensk light maps
    ///       use 256 BGRA entries at the physical offset following its resource flags.
    struct DrawPalette
    {
        /// Select a palette for a raw textured draw.
        /// @note D3DDevice_SetPalette, USA 0x26B530. The HUD passes stage zero and
        /// the palette at texture + 0x14 + index * 4 at 0xD9502.
        FOUNDRY_API static GFunction<void(std::uint32_t, GPointer<const DrawPalette>)>::Resolved Select;

        std::uint32_t Common; ///< Resource type, length and references.
        std::uint32_t Data;   ///< Physical offset of the first entry.
    };

    static_assert(sizeof(DrawPalette) == 8 && offsetof(DrawPalette, Data) == 4);

    /// BLACK's two-dimensional texture reference, including its indexed-colour selection.
    /// @note USA 0x0B2B1D reads the level bias. The active palette pointer at +0x14
    ///       is indexed by the signed byte at +0x67 when the count at +0x66 is nonzero.
    struct DrawTexture
    {
        foundry::host::d3d::layout::Texture Header;          ///< Texture resource at the start of the record.
        std::array<GPointer<const DrawPalette>, 8> Palettes; ///< Slots before the format field at +0x34.
        foundry::Padding<0x40 - 0x34> Unknown34;             ///< Title format and size before the bias.
        float Bias;                                          ///< Mipmap bias.
        foundry::Padding<0x66 - 0x44> Unknown44;             ///< Texture name and flags.
        std::uint8_t Count;                                  ///< Available palettes.
        std::int8_t Active;                                  ///< Selected palette.
    };

    static_assert(sizeof(DrawTexture) == 0x68 && offsetof(DrawTexture, Palettes) == 0x14 && offsetof(DrawTexture, Bias) == 0x40 && offsetof(DrawTexture, Count) == 0x66 && offsetof(DrawTexture, Active) == 0x67);
}
