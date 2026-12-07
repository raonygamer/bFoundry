#include <foundry/text/FontFace.hpp>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H

#include <utility>

namespace foundry::text
{
    struct FontFace::Handles
    {
        FT_Library Library = nullptr;
        FT_Face Face = nullptr;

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
        constexpr FT_Int32 Unscaled = FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP;

        // Gathers an outline's segments as quadratics, in Em units, y down.
        struct Decomposition
        {
            std::vector<Quadratic>& Segments;
            float Scale = 1.0f;
            CurvePoint Start;
            CurvePoint Current;
            bool Open = false;

            CurvePoint point(const FT_Vector* vector) const
            {
                return { static_cast<float>(vector->x) * Scale, -static_cast<float>(vector->y) * Scale };
            }

            void append(CurvePoint control, CurvePoint end)
            {
                Segments.push_back({ Current, control, end });
                Current = end;
            }

            void line(CurvePoint end)
            {
                append({ (Current.X + end.X) * 0.5f, (Current.Y + end.Y) * 0.5f }, end);
            }

            // Closes the contour with a line where its last point is not its first.
            void close()
            {
                if (Open && (Current.X != Start.X || Current.Y != Start.Y))
                {
                    line(Start);
                }
                Open = false;
            }
        };

        Decomposition& of(void* user)
        {
            return *static_cast<Decomposition*>(user);
        }

        int moveTo(const FT_Vector* to, void* user)
        {
            Decomposition& d = of(user);
            d.close();
            d.Start = d.Current = d.point(to);
            d.Open = true;
            return 0;
        }

        int lineTo(const FT_Vector* to, void* user)
        {
            of(user).line(of(user).point(to));
            return 0;
        }

        int conicTo(const FT_Vector* control, const FT_Vector* to, void* user)
        {
            of(user).append(of(user).point(control), of(user).point(to));
            return 0;
        }

        int cubicTo(const FT_Vector* first, const FT_Vector* second, const FT_Vector* to, void* user)
        {
            // TrueType has no cubics; reduced to the quadratic a cubic elevated from one has.
            Decomposition& d = of(user);
            const CurvePoint a = d.point(first);
            const CurvePoint b = d.point(second);
            const CurvePoint end = d.point(to);
            d.append({ 0.75f * (a.X + b.X) - 0.25f * (d.Current.X + end.X), 0.75f * (a.Y + b.Y) - 0.25f * (d.Current.Y + end.Y) }, end);
            return 0;
        }
    }

    FontFace::FontFace(std::vector<std::uint8_t> bytes) :
        m_Bytes(std::move(bytes)),
        m_Handles(std::make_unique<Handles>())
    {
    }

    FontFace::~FontFace() = default;

    std::unique_ptr<FontFace> FontFace::load(std::vector<std::uint8_t> bytes)
    {
        std::unique_ptr<FontFace> face(new FontFace(std::move(bytes)));
        Handles& handles = *face->m_Handles;
        if (FT_Init_FreeType(&handles.Library) != 0 ||
            FT_New_Memory_Face(handles.Library, face->m_Bytes.data(), static_cast<FT_Long>(face->m_Bytes.size()), 0, &handles.Face) != 0 ||
            !FT_IS_SCALABLE(handles.Face) || handles.Face->units_per_EM == 0)
        {
            return nullptr;
        }
        return face;
    }

    bool FontFace::glyph(char32_t character, GlyphInk& ink) const
    {
        const FT_Face face = m_Handles->Face;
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

    bool FontFace::curves(std::uint16_t index, std::vector<Quadratic>& segments) const
    {
        segments.clear();
        const FT_Face face = m_Handles->Face;
        if (FT_Load_Glyph(face, index, Unscaled) != 0 || face->glyph->format != FT_GLYPH_FORMAT_OUTLINE)
        {
            return false;
        }
        constexpr FT_Outline_Funcs Functions = { &moveTo, &lineTo, &conicTo, &cubicTo, 0, 0 };
        Decomposition decomposition = { .Segments = segments, .Scale = Em / static_cast<float>(face->units_per_EM) };
        if (FT_Outline_Decompose(&face->glyph->outline, &Functions, &decomposition) != 0)
        {
            segments.clear();
            return false;
        }
        decomposition.close();
        return !segments.empty();
    }
}
