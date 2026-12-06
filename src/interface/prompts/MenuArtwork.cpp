#include <foundry/interface/prompts/MenuArtwork.hpp>

#include <foundry/fixes/WorldLayout.hpp>

#include <foundry/interface/GameCanvas.hpp>
#include <foundry/interface/artwork/PromptAtlas.hpp>
#include <foundry/ui/ClipGeometry.hpp>
#include <foundry/ui/MenuFont.hpp>

#include <foundry/Padding.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

namespace foundry::interface
{
    namespace
    {
        // A text field's first line, as it lays its text out: in the field's own space. The
        // line's glyphs hang from its top, as Draw2D::text places them, at the font's scale
        // times Size; Height is the layout's, shorter than the capitals of the menus' font.
        struct TextLine
        {
            float Left, Top, Width, Height;
            GPointer<const char16_t> Text;
            GPointer<const ui::Font> Face;
            Padding<0x8> Unknown18;
            float Size;
        };

        static_assert(offsetof(TextLine, Face) == 0x14 && offsetof(TextLine, Size) == 0x20);

        struct LineLayout
        {
            Padding<0x10> Unknown0;
            GPointer<const TextLine> Line;
        };

        // A text field's instance data, as far as its layout goes.
        struct TextLayout
        {
            Padding<0x20> Unknown0;
            GPointer<const LineLayout> Layout;
        };

        // How deep in a clip a caption is looked for.
        constexpr unsigned CaptionDepth = 4;
        constexpr float LeastSize = 12.f;
        constexpr float MostSize = 20.f;
        // The gap between an image and its caption's text, or its clip.
        constexpr float CaptionGap = 4.f;
        constexpr float ClipGap = 2.f;
        constexpr std::string_view AnyKey = "K:KEY";

        GPointer<apt::CIH> firstField(GPointer<apt::CIH> clip, unsigned depth)
        {
            unsigned remaining = 256;
            for (GPointer<apt::CIH> child = clip->firstChild(); child && remaining-- != 0; child = child->Next)
            {
                if (child->text())
                {
                    return child;
                }
                if (depth != 0)
                {
                    if (const GPointer<apt::CIH> field = firstField(child, depth - 1))
                    {
                        return field;
                    }
                }
            }
            return nullptr;
        }

        // Where the middle of line's capitals is, down from its top, in the field's space:
        // the middle of its box where its font is not one the game loaded.
        float capitalsMiddle(const TextLine& line)
        {
            constexpr std::uint16_t Capital = u'H';
            const fixes::layout::Game* const fonts = fixes::layout::Game::get();
            if (!fonts || !line.Face || std::ranges::find(fonts->Fonts, line.Face) == fonts->Fonts.end())
            {
                return .5f * line.Height;
            }
            const GPointer<const ui::Glyph> glyph = line.Face->glyph(Capital);
            const float middle = line.Size * line.Face->ScaleY * (glyph->Top + .5f * glyph->Height);
            return glyph->Code == Capital && std::isfinite(middle) && middle > 0.f ? middle : .5f * line.Height;
        }

        // Where the caption's first line starts, on the stage, across, and its capitals' middle.
        bool captionOrigin(GPointer<apt::CIH> field, float& x, float& y)
        {
            if (!field || !field->text())
            {
                return false;
            }
            const GPointer<const LineLayout> layout = GPointer<const TextLayout>(field->Data)->Layout;
            if (!layout || !layout->Line)
            {
                return false;
            }
            const TextLine& line = *layout->Line;
            if (!(line.Height > 0.f && line.Height < 256.f))
            {
                return false;
            }
            const float middle = line.Top + capitalsMiddle(line);
            const apt::Matrix& local = field->Matrix;
            const float px = local.A * line.Left + local.C * middle + local.X;
            const float py = local.B * line.Left + local.D * middle + local.Y;
            const apt::Matrix parent = ui::ClipGeometry::parentTransform(field);
            const float left = parent.A * px + parent.C * py + parent.X;
            const float centre = parent.B * px + parent.D * py + parent.Y;
            if (!std::isfinite(left) || !std::isfinite(centre))
            {
                return false;
            }
            x = left;
            y = centre;
            return true;
        }
    }

    std::uint32_t MenuArtwork::image(std::string_view name) const noexcept
    {
        const std::uint32_t found = name.empty() ? 0 : m_Atlas.find(name);
        return found == 0 && name.starts_with("K:") ? m_Atlas.find(AnyKey) : found;
    }

    bool MenuArtwork::place(GPointer<apt::CIH> clip, std::string_view name)
    {
        if (!clip || name.empty())
        {
            return false;
        }
        const std::uint32_t image = MenuArtwork::image(name);
        if (image == 0)
        {
            return false;
        }
        m_Anchors.push_back({ clip, clip->Parent, firstField(clip, CaptionDepth), clip->Data, image });
        return true;
    }

    void MenuArtwork::capture(GPointer<apt::CIH> root, float most)
    {
        m_Frame.clear();
        if (!m_Anchors.empty() && root && most > 0.f)
        {
            collect(root, ui::ClipGeometry::stageInset(), most);
        }
    }

    void MenuArtwork::collect(GPointer<apt::CIH> parent, float inset, float most)
    {
        for (GPointer<apt::CIH> child = parent->firstChild(); child; child = child->Next)
        {
            if (!child->visible())
            {
                continue;
            }
            for (const Anchor& anchor : m_Anchors)
            {
                if (anchor.Clip != child || anchor.Parent != parent || anchor.Data != child->Data)
                {
                    continue;
                }
                const std::optional<apt::Bounds> box = m_Geometry.stageBounds(child);
                const float height = box ? box->Bottom - box->Top : 0.f;
                if (!(height > 0.f && std::isfinite(height)))
                {
                    continue;
                }
                const float size = std::clamp(height, LeastSize, MostSize);
                float left = box->Left;
                float middle = .5f * (box->Top + box->Bottom);
                const bool captioned = captionOrigin(anchor.Field, left, middle);
                float opacity = 1.f;
                for (GPointer<apt::CIH> node = child; node; node = node->Parent)
                {
                    opacity *= std::bit_cast<float>(node->CXForm.Words[0]);
                }
                m_Frame.push_back({ anchor.Image, left - size - (captioned ? CaptionGap : ClipGap) + inset, middle - .5f * size, size, std::clamp(std::min(opacity, most), 0.f, 1.f) });
            }
            collect(child, inset, most);
        }
    }

    void MenuArtwork::draw(GameCanvas& canvas)
    {
        if (m_Frame.empty())
        {
            return;
        }
        canvas.drawInMovie([this, &canvas]
        {
            for (const Sprite& sprite : m_Frame)
            {
                canvas.sprite(sprite.Image, sprite.X, sprite.Y, sprite.Size, sprite.Size, sprite.Opacity);
            }
        });
        m_Frame.clear();
    }
}
