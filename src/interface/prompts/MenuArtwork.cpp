#include "MenuArtwork.hpp"
#include "ui/flash/StageGeometry.hpp"
#include "ui/flash/StageProjection.hpp"
#include "ui/menu/FullscreenScenes.hpp"
#include <algorithm>
#include <bit>
#include <blackout/FlashClip.hpp>
#include <blackout/MenuGlyphs.hpp>
#include <blackout/MovieSprites.hpp>
#include <blackout/ServiceRef.hpp>
#include <cmath>
#include <optional>
#include <string_view>
#include <vector>

namespace presentation
{
    namespace
    {
        using namespace blackout::movie;

        struct TextLine
        {
            float Left, Top, Width, Height;
        };

        struct LineLayout
        {
            blackout::Padding<0x10> Header;
            blackout::GPointer<const TextLine> Line;
        };

        struct TextField
        {
            blackout::Padding<0x20> Header;
            blackout::GPointer<const LineLayout> Layout;
        };

        struct Anchor
        {
            ClipHandle Clip, Parent, Field;
            blackout::GPointer<SpriteData> Data;
            std::uint32_t Image;
        };

        std::vector<Anchor> s_Anchors;
        std::optional<blackout::ServiceRef<blackout::MenuGlyphs>> s_Legacy;
        std::optional<blackout::ServiceRef<blackout::SpriteAtlas>> s_Atlas;

        ClipHandle firstField(ClipHandle clip, unsigned depth)
        {
            unsigned remaining = 256;
            for (auto child = firstChild(clip); child && remaining--; child = child->Next)
            {
                if (clipType(child) == TextFieldType && child->Data && child->Data.address() != NoData)
                    return child;
                if (depth)
                    if (auto field = firstField(child, depth - 1))
                        return field;
            }
            return {};
        }

        bool captionOrigin(ClipHandle field, float& x, float& y)
        {
            if (clipType(field) != TextFieldType || !field->Data || field->Data.address() == NoData)
                return false;
            const blackout::GPointer<const TextField> data(field->Data.address());
            const auto layout = data->Layout;
            if (!layout || !layout->Line)
                return false;
            const auto& line = *layout->Line;
            if (!(line.Height > 0 && line.Height < 256))
                return false;
            const float middle = line.Top + .5f * line.Height;
            const auto& local = field->Transform;
            const float px = local.A * line.Left + local.C * middle + local.X;
            const float py = local.B * line.Left + local.D * middle + local.Y;
            const auto parent = ui::StageGeometry::parentTransform(field);
            const float left = parent.A * px + parent.C * py + parent.X;
            const float center = parent.B * px + parent.D * py + parent.Y;
            if (!std::isfinite(left) || !std::isfinite(center))
                return false;
            x = left;
            y = center;
            return true;
        }

        void collect(const blackout::MovieSpriteFrame& frame, const ui::StageProjection& stage, ClipHandle parent, float opacity)
        {
            for (auto child = firstChild(parent); child; child = child->Next)
            {
                if (!(child->Flags & ShownFlag))
                    continue;
                for (const auto& anchor : s_Anchors)
                {
                    if (anchor.Clip != child || anchor.Parent != parent || anchor.Data != child->Data)
                        continue;
                    float box[4];
                    if (!frame.stageBounds(child.address(), box))
                        continue;
                    const auto height = box[3] - box[1];
                    if (!(height > 0 && std::isfinite(height)))
                        continue;
                    const float size = std::clamp(height, 12.f, 20.f);
                    float left = box[0], middle = (box[1] + box[3]) * .5f;
                    const bool hasCaption = captionOrigin(anchor.Field, left, middle);
                    const float x = (left - size - (hasCaption ? 4.f : 2.f) + stage.Inset) * stage.ScaleX;
                    const float y = (middle - .5f * size) * stage.ScaleY;
                    const float h = size * stage.ScaleY, w = h / frame.Aspect;
                    float alpha = 1.f;
                    for (auto node = child; node; node = node->Parent)
                        alpha *= std::bit_cast<float>(node->Colours[0]);
                    frame.submit({ anchor.Image, x + (size * stage.ScaleX - w) * .5f, y, w, h, std::clamp(std::min(alpha, opacity), 0.f, 1.f) });
                }
                collect(frame, stage, child, opacity);
            }
        }
    }

    void MenuArtwork::clear()
    {
        s_Anchors.clear();
    }

    void MenuArtwork::stop()
    {
        clear();
        s_Atlas.reset();
        s_Legacy.reset();
    }

    const blackout::MenuGlyphs& MenuArtwork::service()
    {
        if (s_Legacy && *s_Legacy)
            return **s_Legacy;
        static constexpr blackout::MenuGlyphs s_Glyphs{ [](X86Context&, std::uint32_t address, const char* name)
        {
            ClipHandle clip(address);
            if (!clip || !name)
                return false;
            auto image = (*s_Atlas)->find(name);
            if (!image && std::string_view(name).starts_with("K:"))
                image = (*s_Atlas)->find("K:KEY");
            if (!image)
                return false;
            s_Anchors.push_back({ clip, clip->Parent, firstField(clip, 4), clip->Data, image });
            return true;
        } };
        return s_Glyphs;
    }

    bool MenuArtwork::publish(const blackout::ModAPI& api)
    {
        s_Atlas.emplace(api, blackout::SpriteAtlasService);
        if (!*s_Atlas)
        {
            s_Legacy.emplace(api, blackout::MenuGlyphsService);
            return bool(*s_Legacy);
        }
        static constexpr blackout::MovieSprites s_Sprites{
            [](std::uint32_t clip)
        {
            return std::ranges::find(s_Anchors, ClipHandle(clip), &Anchor::Clip) != s_Anchors.end();
        },
            []
        {
            return !s_Anchors.empty() && ui::FullscreenScenes::opacity() > 0.f;
        },
            [](const blackout::MovieSpriteFrame& frame)
        {
            ui::StageProjection stage{};
            const float opacity = ui::FullscreenScenes::opacity();
            const auto page = *retail::MenuRequest::Current;
            if (page && frame.Root && !s_Anchors.empty() && frame.Aspect > 0 && opacity > 0 && ui::StageProjection::forPage(*page, stage))
                collect(frame, stage, ClipHandle(frame.Root), opacity);
        }
        };
        return api.publishService(blackout::MenuGlyphsService, &service()) && api.publishService(blackout::MovieSpritesService, &s_Sprites);
    }
}
