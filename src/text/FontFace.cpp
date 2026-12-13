#include <foundry/text/FontFace.hpp>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H

#include <utility>

namespace foundry::text
{
    /// Owns the native face and its FreeType library.
    struct FontFace::Handles
    {
        FT_Library Library = nullptr; ///< FreeType context kept alive through face destruction.
        FT_Face Face = nullptr;       ///< Memory face used for glyph queries.

        /// Releases the face before the library, including after a partial load.
        ~Handles()
        {
            if (Face)
            {
                FT_Done_Face(Face);
            }
            if (Library)
            {
                FT_Done_FreeType(Library);
            }
        }
    };

    namespace
    {
        /// Loads design-space outlines without hinting or embedded bitmaps.
        constexpr FT_Int32 Unscaled = FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP;

        /// Gathers an outline's segments as quadratics, in Em units, y down.
        struct Decomposition
        {
            std::vector<Quadratic>& Segments; ///< Caller-owned destination for every contour.
            float Scale = 1.0f;               ///< Multiplier from design coordinates to FontFace::Em units.
            CurvePoint Start;                 ///< Point to reconnect when closing this contour.
            CurvePoint Current;               ///< Endpoint from which the next segment starts.
            bool Open = false;                ///< Whether a contour still needs closing.

            /// Converts a FreeType point into the shared outline coordinate space.
            ///
            /// @param vector Design-space position.
            /// @return Scaled position with Y increasing downward.
            CurvePoint Point(const FT_Vector* vector) const
            {
                return { static_cast<float>(vector->x) * Scale, -static_cast<float>(vector->y) * Scale };
            }

            /// Emits one segment and advances to its endpoint.
            ///
            /// @param control Off-curve control in outline units.
            /// @param end Next point on the contour.
            void Append(CurvePoint control, CurvePoint end)
            {
                Segments.push_back({ Current, control, end });
                Current = end;
            }

            /// Represents a straight edge with the midpoint as control.
            ///
            /// @param end Next endpoint in outline units.
            void Line(CurvePoint end)
            {
                Append({ (Current.X + end.X) * 0.5f, (Current.Y + end.Y) * 0.5f }, end);
            }

            /// Closes the contour with a line where its last point is not its first.
            void Close()
            {
                if (Open && (Current.X != Start.X || Current.Y != Start.Y))
                {
                    Line(Start);
                }
                Open = false;
            }
        };

        /// Recovers the state supplied to the FreeType callbacks.
        ///
        /// @param user Non-null Decomposition passed to FreeType.
        /// @return The caller's decomposition object.
        Decomposition& Of(void* user)
        {
            return *static_cast<Decomposition*>(user);
        }

        /// Closes the preceding contour and starts a new one.
        ///
        /// @param to New design-space endpoint.
        /// @param user Non-null Decomposition passed to FreeType.
        /// @return Zero to continue decomposing.
        int MoveTo(const FT_Vector* to, void* user)
        {
            Decomposition& d = Of(user);
            d.Close();
            d.Start = d.Current = d.Point(to);
            d.Open = true;
            return 0;
        }

        /// Adds a straight edge to the current contour.
        ///
        /// @param to New design-space endpoint.
        /// @param user Non-null Decomposition passed to FreeType.
        /// @return Zero to continue decomposing.
        int LineTo(const FT_Vector* to, void* user)
        {
            Of(user).Line(Of(user).Point(to));
            return 0;
        }

        /// Appends the quadratic supplied by FreeType.
        ///
        /// @param control Design-space quadratic control point.
        /// @param to New design-space endpoint.
        /// @param user Non-null Decomposition passed to FreeType.
        /// @return Zero to continue decomposing.
        int ConicTo(const FT_Vector* control, const FT_Vector* to, void* user)
        {
            Of(user).Append(Of(user).Point(control), Of(user).Point(to));
            return 0;
        }

        /// Reduces a cubic to the quadratic that would elevate to it when possible.
        ///
        /// @param first Cubic control nearest the current point.
        /// @param second Cubic control nearest the endpoint.
        /// @param to New design-space endpoint.
        /// @param user Non-null Decomposition passed to FreeType.
        /// @return Zero to continue decomposing.
        int CubicTo(const FT_Vector* first, const FT_Vector* second, const FT_Vector* to, void* user)
        {
            // TrueType has no cubics; reduced to the quadratic a cubic elevated from one has.
            Decomposition& d = Of(user);
            const CurvePoint a = d.Point(first);
            const CurvePoint b = d.Point(second);
            const CurvePoint end = d.Point(to);
            d.Append({ 0.75f * (a.X + b.X) - 0.25f * (d.Current.X + end.X), 0.75f * (a.Y + b.Y) - 0.25f * (d.Current.Y + end.Y) }, end);
            return 0;
        }
    }

    FontFace::FontFace(std::vector<std::uint8_t> contents) :
        bytes(std::move(contents)),
        handles(std::make_unique<Handles>())
    {
    }

    FontFace::~FontFace() = default;

    std::unique_ptr<FontFace> FontFace::Load(std::vector<std::uint8_t> bytes)
    {
        std::unique_ptr<FontFace> face(new FontFace(std::move(bytes)));
        Handles& handles = *face->handles;
        if (FT_Init_FreeType(&handles.Library) != 0 ||
            FT_New_Memory_Face(handles.Library, face->bytes.data(), static_cast<FT_Long>(face->bytes.size()), 0, &handles.Face) != 0 ||
            !FT_IS_SCALABLE(handles.Face) || handles.Face->units_per_EM == 0)
        {
            return nullptr;
        }
        return face;
    }

    bool FontFace::Glyph(char32_t character, GlyphInk& ink) const
    {
        const FT_Face face = handles->Face;
        const FT_UInt index = FT_Get_Char_Index(face, character);
        if (index == 0 || index > 0xFFFF || FT_Load_Glyph(face, index, Unscaled) != 0 || face->glyph->format != FT_GLYPH_FORMAT_OUTLINE)
        {
            return false;
        }
        FT_BBox box = {};
        FT_Outline_Get_CBox(&face->glyph->outline, &box);
        const float unit = 1.0f / static_cast<float>(face->units_per_EM);
        ink = {
            .Index = static_cast<std::uint16_t>(index),
            .Left = static_cast<float>(box.xMin) * unit,
            .Top = -static_cast<float>(box.yMax) * unit,
            .Right = static_cast<float>(box.xMax) * unit,
            .Bottom = -static_cast<float>(box.yMin) * unit,
        };
        return true;
    }

    bool FontFace::Curves(std::uint16_t index, std::vector<Quadratic>& segments) const
    {
        segments.clear();
        const FT_Face face = handles->Face;
        if (FT_Load_Glyph(face, index, Unscaled) != 0 || face->glyph->format != FT_GLYPH_FORMAT_OUTLINE)
        {
            return false;
        }
        constexpr FT_Outline_Funcs Functions = { &MoveTo, &LineTo, &ConicTo, &CubicTo, 0, 0 };
        Decomposition decomposition = { .Segments = segments, .Scale = Em / static_cast<float>(face->units_per_EM) };
        if (FT_Outline_Decompose(&face->glyph->outline, &Functions, &decomposition) != 0)
        {
            segments.clear();
            return false;
        }
        decomposition.Close();
        return !segments.empty();
    }
}
