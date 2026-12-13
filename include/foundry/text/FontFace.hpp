#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace foundry::text
{
    /// Coordinate on an outline or its control polygon.
    struct FOUNDRY_API CurvePoint
    {
        float X = 0.0f; ///< Horizontal coordinate increasing to the right.
        float Y = 0.0f; ///< Vertical coordinate increasing downward.
    };

    /// A quadratic Bézier segment of an outline, in Em units, y down.
    struct FOUNDRY_API Quadratic
    {
        CurvePoint Start;   ///< First point on the contour.
        CurvePoint Control; ///< Off-curve point defining both endpoint tangents.
        CurvePoint End;     ///< Last point on the segment.
    };

    /// A glyph's index and its ink's bounds, as fractions of the em, y down.
    struct FOUNDRY_API GlyphInk
    {
        std::uint16_t Index = 0; ///< Face-local glyph number.
        float Left = 0.0f;       ///< Leftmost control box coordinate in ems.
        float Top = 0.0f;        ///< Upper edge relative to the baseline in ems.
        float Right = 0.0f;      ///< Rightmost control box coordinate in ems.
        float Bottom = 0.0f;     ///< Lower edge relative to the baseline in ems.
    };

    /// Owns a scalable memory face and its underlying bytes.
    ///
    /// @note Use from one thread at a time. Even queries change the FreeType glyph slot.
    class FOUNDRY_API FontFace
    {
    public:
        /// Coordinate units per em in extracted outline segments.
        static constexpr float Em = 2048.0f;

        /// Releases the FreeType face before its backing storage.
        ~FontFace();
        /// Keeps FreeType's memory face bound to a single owner.
        FontFace(const FontFace&) = delete;
        /// Keeps FreeType's memory face bound to a single owner.
        FontFace& operator=(const FontFace&) = delete;

        /// Opens the first scalable font in a memory buffer.
        ///
        /// @param bytes Font file contents transferred to the face.
        /// @return Owned face, or null if initialization fails, the face is unavailable or the em size is zero.
        static std::unique_ptr<FontFace> Load(std::vector<std::uint8_t> bytes);

        /// Looks up a character's unhinted outline bounds.
        ///
        /// @param character Unicode character to map.
        /// @param ink Receives the glyph index and control box in ems.
        /// @return False for a missing, oversized or unloadable index or a non-outline glyph.
        bool Glyph(char32_t character, GlyphInk& ink) const;
        /// Decomposes an outline into closed contours of quadratic segments.
        ///
        /// @param index Face-local glyph number.
        /// @param segments Replaced with segments in Em units, Y increasing downward.
        /// @return False with empty output if the outline cannot be loaded or decomposed or has no segments.
        bool Curves(std::uint16_t index, std::vector<Quadratic>& segments) const;

    private:
        /// Native library and face state hidden from mod headers.
        struct Handles;

        /// Retains the font buffer before creating native handles.
        ///
        /// @param contents Bytes transferred to the memory face.
        explicit FontFace(std::vector<std::uint8_t> contents);

        std::vector<std::uint8_t> bytes;  ///< File contents referenced by FreeType for the face lifetime.
        std::unique_ptr<Handles> handles; ///< Private FreeType state destroyed before the bytes.
    };
}
