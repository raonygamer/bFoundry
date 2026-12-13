#include <foundry/interface/prompts/MenuArtwork.hpp>

#include <foundry/black/Game.hpp>

#include <foundry/interface/GameCanvas.hpp>
#include <foundry/interface/artwork/PromptAtlas.hpp>
#include <foundry/ui/ClipGeometry.hpp>
#include <foundry/ui/MenuFont.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

namespace foundry::interface
{
    /// Caption measurement, search bounds and spacing for footer icons.
    namespace
    {
        /// How deep in a clip a caption is looked for.
        constexpr unsigned CaptionDepth = 4;
        constexpr float LeastSize = 12.f; ///< Smallest icon edge in canvas units.
        constexpr float MostSize = 20.f;  ///< Largest icon edge in canvas units.
        /// The gap between an image and its caption's text, or its clip.
        constexpr float CaptionGap = 4.f;
        constexpr float ClipGap = 2.f;               ///< Gap from the clip bounds when no caption can be measured.
        constexpr std::string_view AnyKey = "K:KEY"; ///< Generic image for missing keyboard artwork.

        /// Searches depth first for a text field, checking at most 256 siblings per list.
        ///
        /// @param clip Live parent to search.
        /// @param depth Further descents permitted after inspecting immediate children.
        /// @return First text clip, or null if none is found within the limits.
        GPointer<apt::CIH> FirstField(GPointer<apt::CIH> clip, unsigned depth)
        {
            unsigned remaining = 256;
            for (GPointer<apt::CIH> child = clip->GetFirstChild(); child && remaining-- != 0; child = child->Next)
            {
                if (child->GetText())
                {
                    return child;
                }
                if (depth != 0)
                {
                    if (const GPointer<apt::CIH> field = FirstField(child, depth - 1))
                    {
                        return field;
                    }
                }
            }
            return nullptr;
        }

        /// Estimates the vertical centre of capitals using the font's H glyph.
        ///
        /// @param line Line in the text field's space.
        /// @return Distance below the line top, falling back to half the layout height for an unknown font or
        ///         invalid metrics.
        float CapitalsMiddle(const apt::TextLine& line)
        {
            constexpr std::uint16_t Capital = u'H';
            const black::Game* const fonts = black::Game::Get();
            if (!fonts || !line.Face || std::ranges::find(fonts->Fonts, line.Face) == fonts->Fonts.end())
            {
                return .5f * line.Height;
            }
            const GPointer<const black::FontGlyph> glyph = line.Face->Glyph(Capital);
            const float middle = line.Size * line.Face->ScaleY * (glyph->Top + .5f * glyph->Height);
            return glyph->Code == Capital && std::isfinite(middle) && middle > 0.f ? middle : .5f * line.Height;
        }

        /// Transforms the first line's start and capital centre to stage coordinates.
        ///
        /// @param field Possible caption field.
        /// @param x Receives the left edge.
        /// @param y Receives the capital centre.
        /// @return False for absent layout, invalid height or nonfinite coordinates, leaving outputs untouched.
        bool CaptionOrigin(GPointer<apt::CIH> field, float& x, float& y)
        {
            const GPointer<apt::TextInst> text = field ? field->GetText() : nullptr;
            if (!text || !text->Layout || !text->Layout->Line)
            {
                return false;
            }
            const apt::TextLine& line = *text->Layout->Line;
            if (!(line.Height > 0.f && line.Height < 256.f))
            {
                return false;
            }
            const float middle = line.Top + CapitalsMiddle(line);
            const apt::Matrix& local = field->Matrix;
            const float px = local.A * line.Left + local.C * middle + local.X;
            const float py = local.B * line.Left + local.D * middle + local.Y;
            const apt::Matrix parent = ui::ClipGeometry::ParentTransform(field);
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

    std::uint32_t MenuArtwork::Image(std::string_view name) const noexcept
    {
        const std::uint32_t found = name.empty() ? 0 : atlas.Find(name);
        return found == 0 && name.starts_with("K:") ? atlas.Find(AnyKey) : found;
    }

    bool MenuArtwork::Place(GPointer<apt::CIH> clip, std::string_view name)
    {
        if (!clip || name.empty())
        {
            return false;
        }
        const std::uint32_t image = MenuArtwork::Image(name);
        if (image == 0)
        {
            return false;
        }
        anchors.push_back({ clip, clip->Parent, FirstField(clip, CaptionDepth), clip->Data, image });
        return true;
    }

    void MenuArtwork::Capture(GPointer<apt::CIH> root, float most)
    {
        frame.clear();
        if (!anchors.empty() && root && most > 0.f)
        {
            Collect(root, ui::ClipGeometry::GetStageInset(), most);
        }
    }

    void MenuArtwork::Collect(GPointer<apt::CIH> parent, float inset, float most)
    {
        for (GPointer<apt::CIH> child = parent->GetFirstChild(); child; child = child->Next)
        {
            if (!child->IsVisible())
            {
                continue;
            }
            for (const Anchor& anchor : anchors)
            {
                if (anchor.Clip != child || anchor.Parent != parent || anchor.Data != child->Data)
                {
                    continue;
                }
                const std::optional<apt::Bounds> box = geometry.StageBounds(child);
                const float height = box ? box->Bottom - box->Top : 0.f;
                if (!(height > 0.f && std::isfinite(height)))
                {
                    continue;
                }
                const float size = std::clamp(height, LeastSize, MostSize);
                float left = box->Left;
                float middle = .5f * (box->Top + box->Bottom);
                const bool captioned = CaptionOrigin(anchor.Field, left, middle);
                float opacity = 1.f;
                for (GPointer<apt::CIH> node = child; node; node = node->Parent)
                {
                    opacity *= std::bit_cast<float>(node->CXForm.Words[0]);
                }
                frame.push_back({ anchor.Image, left - size - (captioned ? CaptionGap : ClipGap) + inset, middle - .5f * size, size, std::clamp(std::min(opacity, most), 0.f, 1.f) });
            }
            Collect(child, inset, most);
        }
    }

    void MenuArtwork::Draw(GameCanvas& canvas)
    {
        if (frame.empty())
        {
            return;
        }
        canvas.DrawInMovie([this, &canvas]
        {
            for (const Sprite& sprite : frame)
            {
                canvas.Sprite(sprite.Image, sprite.X, sprite.Y, sprite.Size, sprite.Size, sprite.Opacity);
            }
        });
        frame.clear();
    }
}
