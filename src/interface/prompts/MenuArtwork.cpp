#include "MenuArtwork.hpp"
#include "interface/artwork/PromptAtlas.hpp"
#include "interface/hud/GameCanvas.hpp"
#include "ui/flash/StageGeometry.hpp"
#include "ui/flash/StageProjection.hpp"
#include "ui/menu/FullscreenScenes.hpp"
#include <algorithm>
#include <bit>
#include <blackout/FlashClip.hpp>
#include <blackout/GAllocator.hpp>
#include <blackout/GFunction.hpp>
#include <blackout/MenuFrame.hpp>
#include <blackout/MenuGlyphs.hpp>
#include <blackout/MovieSprites.hpp>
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
        std::vector<blackout::ViewSprite> s_Frame;
        blackout::GPointer<blackout::ClipBounds> s_Bounds;

        bool stageBounds(ClipHandle clip, float (&out)[4])
        {
            auto node = clip;
            for (unsigned depth = 0; node && depth < 32; ++depth, node = node->Parent)
                if (!(node->Flags & ShownFlag))
                    return false;
            if (node)
                return false;
            if (!s_Bounds)
                s_Bounds = blackout::GAllocator::allocate<blackout::ClipBounds>();
            if (!s_Bounds)
                return false;
            static constexpr blackout::GFunction<void()> s_Measure{ 0xe9310 };
            s_Measure.withRegisters({ { blackout::GuestRegister::EAX, s_Bounds.address() }, { blackout::GuestRegister::ECX, clip.address() } });
            const auto b = *s_Bounds;
            if (!(b.Right >= b.Left && b.Bottom >= b.Top))
                return false;
            const auto m = ui::StageGeometry::parentTransform(clip);
            const float x0 = m.A * b.Left, x1 = m.A * b.Right, y0 = m.C * b.Top, y1 = m.C * b.Bottom;
            const float u0 = m.B * b.Left, u1 = m.B * b.Right, v0 = m.D * b.Top, v1 = m.D * b.Bottom;
            out[0] = std::min(x0, x1) + std::min(y0, y1) + m.X;
            out[2] = std::max(x0, x1) + std::max(y0, y1) + m.X;
            out[1] = std::min(u0, u1) + std::min(v0, v1) + m.Y;
            out[3] = std::max(u0, u1) + std::max(v0, v1) + m.Y;
            return true;
        }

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

        void collect(const ui::StageProjection& stage, ClipHandle parent, float opacity, float aspect, const auto& bounds, const auto& submit)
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
                    if (!bounds(child, box))
                        continue;
                    const auto height = box[3] - box[1];
                    if (!(height > 0 && std::isfinite(height)))
                        continue;
                    const float size = std::clamp(height, 12.f, 20.f);
                    float left = box[0], middle = (box[1] + box[3]) * .5f;
                    const bool hasCaption = captionOrigin(anchor.Field, left, middle);
                    const float x = (left - size - (hasCaption ? 4.f : 2.f) + stage.Inset) * stage.ScaleX;
                    const float y = (middle - .5f * size) * stage.ScaleY;
                    const float h = size * stage.ScaleY, w = h / aspect;
                    float alpha = 1.f;
                    for (auto node = child; node; node = node->Parent)
                        alpha *= std::bit_cast<float>(node->Colours[0]);
                    submit(blackout::ViewSprite{ anchor.Image, x + (size * stage.ScaleX - w) * .5f, y, w, h, std::clamp(std::min(alpha, opacity), 0.f, 1.f) });
                }
                collect(stage, child, opacity, aspect, bounds, submit);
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
        s_Frame.clear();
        blackout::GAllocator::free(s_Bounds);
        s_Bounds = {};
    }

    const blackout::MenuGlyphs& MenuArtwork::service()
    {
        static constexpr blackout::MenuGlyphs s_Glyphs{ [](X86Context&, std::uint32_t address, const char* name)
        {
            return place(address, name);
        } };
        return s_Glyphs;
    }

    bool MenuArtwork::place(std::uint32_t address, const char* name)
    {
        ClipHandle clip(address);
        if (!clip || !name)
            return false;
        auto image = PromptAtlas::names().find(name);
        if (!image && std::string_view(name).starts_with("K:"))
            image = PromptAtlas::names().find("K:KEY");
        if (!image)
            return false;
        s_Anchors.push_back({ clip, clip->Parent, firstField(clip, 4), clip->Data, image });
        return true;
    }

    bool MenuArtwork::isAnchor(std::uint32_t clip)
    {
        return std::ranges::find(s_Anchors, ClipHandle(clip), &Anchor::Clip) != s_Anchors.end();
    }

    void MenuArtwork::capture(std::uint32_t root)
    {
        s_Frame.clear();
        const ClipHandle movie(root);
        const auto page = *retail::MenuRequest::Current;
        ui::StageProjection stage{};
        const auto opacity = ui::FullscreenScenes::opacity();
        if (!s_Anchors.empty() && page && page->Page[0] && clipType(movie) == MovieType && depth(movie) == 4 && opacity > 0 && ui::StageProjection::forPage(*page, stage))
            collect(stage, movie, opacity, GameCanvas::aspect(), stageBounds, [](const blackout::ViewSprite& sprite)
            {
                s_Frame.push_back(sprite);
            });
    }

    bool MenuArtwork::publish(const blackout::ModAPI& api)
    {
        static constexpr blackout::HUDLayer s_Layer{ []
        {
            return !s_Frame.empty();
        }, [](const blackout::HUDCanvas& canvas)
        {
            for (const auto& sprite : s_Frame)
                GameCanvas::instance().sprite(sprite.Image, sprite.X * canvas.Width, sprite.Y * 480, sprite.Width * canvas.Width, sprite.Height * 480, sprite.Opacity);
            s_Frame.clear();
        } };
        static constexpr blackout::MovieSprites s_Sprites{ isAnchor, []
        {
            return !s_Anchors.empty() && ui::FullscreenScenes::opacity() > 0;
        }, [](const blackout::MovieSpriteFrame& frame)
        {
            const auto page = *retail::MenuRequest::Current;
            ui::StageProjection stage{};
            const auto opacity = ui::FullscreenScenes::opacity();
            if (page && frame.Root && frame.Aspect > 0 && opacity > 0 && !s_Anchors.empty() && ui::StageProjection::forPage(*page, stage))
                collect(stage, ClipHandle(frame.Root), opacity, frame.Aspect, [&](ClipHandle clip, float (&box)[4])
                {
                    return frame.stageBounds(clip.address(), box);
                }, frame.Submit);
        } };
        return api.publishService(blackout::MovieSpritesService, &s_Sprites) && api.publishService(blackout::MenuGlyphsService, &service()) && api.publishService("hud.layer.blackout-runtime.menu-artwork", &s_Layer);
    }
}
