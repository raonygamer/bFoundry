#include <foundry/interface/artwork/InlineRenderer.hpp>

#include <foundry/GAddress.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Draw2D.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/interface/Draw2D.hpp>
#include <foundry/interface/HUDPlacement.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

#include <bjit/guest/HostCall.hpp>

#include <array>
#include <utility>

namespace foundry::interface
{
    namespace
    {
        // Draw2D::text drawing its rectangles: call Batch2D::TexturedRectangles; movss.
        constexpr game::CodeSite TextRectangles = { 0x000D987B, "E8 ? ? ? ? F3 0F 10 45 F8 F3 0F 10 4D A0" };
        constexpr GAddress TextRectanglesReturn = { 0x000D9880 };

        // Each thread's own, as the game draws text on more than one: while a text with the
        // artwork draws, and since a pickup's line with the artwork was laid out, until the
        // next is.
        thread_local bool Inline = false;
        thread_local bool Pickup = false;

        // An image's size against the line's height, to match the keycaps' look.
        constexpr float ImageScale = 1.65f;

        // Draw2D::text's stack: void (font, text, x, y, size, colour), stdcall.
        struct TextCall
        {
            bjit::guest::Address Return;
            GPointer<const black::Font> Face;
            GPointer<const char16_t> Text;
        };

        struct LayoutCall
        {
            bjit::guest::Address Return;
            std::uint32_t Placement;
            GPointer<InlineFont::Run> Run;
        };

        // Batch2D::TexturedRectangles' stack: (offset, count, uv), cdecl, the corners in EAX.
        struct RectanglesCall
        {
            bjit::guest::Address Return;
            std::uint32_t Offset;
            std::uint32_t Count;
            GPointer<SpriteRect> UV;
        };

        // Fits box around the image's ink, centred, as large as the line is high.
        void Fit(SpriteRect& box, const SpriteRect& ink)
        {
            const float width = ink.Right - ink.Left;
            const float height = ink.Bottom - ink.Top;
            const float scale = ImageScale * (box.Bottom - box.Top) / std::max({ 1.f / PromptAtlas::Side, width, height });
            const float x = .5f * (box.Left + box.Right);
            const float y = .5f * (box.Top + box.Bottom);
            box = { x - .5f * width * scale, y - .5f * height * scale, x + .5f * width * scale, y + .5f * height * scale };
        }

        // Binds material to the 2D drawing, drawing what it holds first.
        void Bind(bjit::guest::Address material)
        {
            if (*black::Batch2D::VertexCount != 0)
            {
                black::Batch2D::Flush();
            }
            *black::Draw2D::Material = material;
            black::Draw2D::ApplyMaterial();
        }
    }

    bool InlineRenderer::Install(HookGroup& hooks, HUDPlacement& hud)
    {
        constexpr std::array Sites = { TextRectangles };
        if (!black::Draw2D::Text || !black::Batch2D::TexturedRectangles || !black::Pickups::LayOutLine || !black::Batch2D::Flush || !black::Draw2D::ApplyMaterial)
        {
            Logger::Warn("interface: inline prompt artwork disabled: 2D text drawing not found");
            return false;
        }
        if (!atlas.IsLoaded() || !game::Present(game::CodeSearch(*GetRunner().Machine), "the prompts' artwork in text", Sites))
        {
            return false;
        }
        hooks.HookFunction(black::Draw2D::Text, [this](bjit::guest::CallFrame& frame)
        {
            Text(frame, false);
        });
        hooks.HookFunction(black::Pickups::LayOutLine, [this](bjit::guest::CallFrame& frame)
        {
            Text(frame, true);
        });
        hud.SetTexturedBatch([this](bjit::guest::CallFrame& frame, const std::function<void()>& draw)
        {
            return Rectangles(frame, draw);
        });
        return true;
    }

    void InlineRenderer::Text(bjit::guest::CallFrame& frame, bool pickup)
    {
        const bjit::guest::Address stack = frame.GetRegister(bjit::guest::Register::ESP);
        TextCall& draw = *GPointer<TextCall>(stack);
        LayoutCall& layout = *GPointer<LayoutCall>(stack);
        const GPointer<InlineFont::Run> run = pickup ? layout.Run : nullptr;
        GPointer<const black::Font> source = draw.Face;
        GPointer<const char16_t> characters = draw.Text;
        if (pickup)
        {
            source = run ? run->Face : nullptr;
            characters = run ? run->String : nullptr;
            Pickup = false;
        }
        if (!source || !characters)
        {
            frame.CallOriginal();
            return;
        }
        const std::u16string_view string(characters.Get());
        if (!InlineFont::ContainsArt(string))
        {
            frame.CallOriginal();
            return;
        }
        std::unique_ptr<InlineFont> font;
        {
            std::scoped_lock lock(mutex);
            if (!fonts.empty())
            {
                font = std::move(fonts.back());
                fonts.pop_back();
            }
        }
        if (!font)
        {
            font = std::make_unique<InlineFont>();
        }
        if (font->Prepare(source, string, pickup))
        {
            if (pickup)
            {
                *font->GetRun() = *run;
                font->GetRun()->Face = font->GetFace();
                layout.Run = font->GetRun();
                frame.CallOriginal();
                layout.Run = run;
                Pickup = frame.GetRegister(bjit::guest::Register::EAX) != 0;
            }
            else
            {
                const bool prior = std::exchange(Inline, true);
                draw.Face = font->GetFace();
                frame.CallOriginal();
                draw.Face = source;
                Inline = prior;
            }
        }
        else
        {
            frame.CallOriginal();
        }
        std::scoped_lock lock(mutex);
        fonts.push_back(std::move(font));
    }

    bool InlineRenderer::Rectangles(bjit::guest::CallFrame& frame, const std::function<void()>& draw)
    {
        if (!Inline && !Pickup)
        {
            return false;
        }
        RectanglesCall& call = *GPointer<RectanglesCall>(frame.GetRegister(bjit::guest::Register::ESP));
        const GPointer<SpriteRect> points(frame.GetRegister(bjit::guest::Register::EAX));
        const bool pickup = Pickup && points.GetAddress() == black::Pickups::Positions.GetAddress() && call.UV.GetAddress() == black::Pickups::Coordinates.GetAddress();
        if (!pickup && !(Inline && call.Return == bjit::guest::Address{ TextRectanglesReturn }))
        {
            return false;
        }
        const RectanglesCall data = call;
        // Each part is drawn as the call was made: the colour is in ECX, which the drawing
        // does not keep, nor EDX.
        const std::uint32_t colour = frame.GetRegister(bjit::guest::Register::ECX);
        const std::uint32_t edx = frame.GetRegister(bjit::guest::Register::EDX);
        const auto submit = [&](std::uint32_t first, std::uint32_t count)
        {
            if (count == 0)
            {
                return;
            }
            frame.GetRegister(bjit::guest::Register::EAX) = (points + first).GetAddress();
            frame.GetRegister(bjit::guest::Register::ECX) = colour;
            frame.GetRegister(bjit::guest::Register::EDX) = edx;
            call.UV = data.UV + first;
            call.Count = count;
            draw();
        };
        GPointer<TextureHeader> texture;
        const bjit::guest::Address previous = *black::Draw2D::Material;
        std::uint32_t start = 0;
        for (std::uint32_t index = 0; index < data.Count; ++index)
        {
            SpriteRect& uv = data.UV[index];
            const std::int32_t image = InlineFont::Image(uv);
            if (image < 0)
            {
                continue;
            }
            if (!texture && !(texture = atlas.Texture()))
            {
                break;
            }
            submit(start, index - start);
            const SpriteRect savedUV = uv;
            const SpriteRect savedPoints = points[index];
            const SpriteRect& ink = atlas.Ink(static_cast<std::uint32_t>(image));
            if (pickup)
            {
                uv = ink;
                Fit(points[index], ink);
            }
            else
            {
                const float x = static_cast<float>(image % PromptAtlas::Grid) / PromptAtlas::Grid;
                const float y = static_cast<float>(image / PromptAtlas::Grid) / PromptAtlas::Grid;
                uv = { x, y, x + 1.f / PromptAtlas::Grid, y + 1.f / PromptAtlas::Grid };
            }
            Bind(texture.GetAddress());
            submit(index, 1);
            Bind(previous);
            uv = savedUV;
            points[index] = savedPoints;
            start = index + 1;
        }
        if (start == 0)
        {
            frame.GetRegister(bjit::guest::Register::EAX) = points.GetAddress();
            return false;
        }
        submit(start, data.Count - start);
        call = data;
        return true;
    }
}
