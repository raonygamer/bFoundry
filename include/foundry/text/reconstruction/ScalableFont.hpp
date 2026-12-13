#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>
#include <string_view>

namespace foundry::text
{
    /// Encodes reconstructed bitmap glyphs as a standalone TrueType font.
    class FOUNDRY_API ScalableFont
    {
    public:
        /// Builds a font with the source metrics, skipping artwork and untraceable glyphs.
        ///
        /// @param face Atlas and layout metrics to reconstruct.
        /// @param family Nonempty family name of up to 100 bytes, widened byte by byte.
        /// @param fingerprint Source identifier to store in the BKID table.
        /// @param big Optional larger face supplying the ©, ® and ™ outlines where available.
        /// @return Owned font bytes, empty for invalid face or family data or if no drawable glyph survives.
        static std::vector<std::uint8_t> Build(const BitmapFace& face, std::string_view family, std::uint64_t fingerprint = 0, const BitmapFace* big = nullptr);
    };
}
