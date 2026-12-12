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
        // Draw2D::text drawing its rectangles: call Batch2D::texturedRectangles; movss.
        constexpr game::CodeSite TextRectangles = { 0x000D987B, "E8 ? ? ? ? F3 0F 10 45 F8 F3 0F 10 4D A0" };
        constexpr GAddress TextRectanglesReturn = { 0x000D9880 };

        // Each thread's own, as the game draws text on more than one: while a text with the
        // artwork draws, and since a pickup's line with the artwork was laid out, until the
        // next is.
        thread_local bool s_Inline = false;
        thread_local bool s_Pickup = false;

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

        // Batch2D::texturedRectangles' stack: (offset, count, uv), cdecl, the corners in EAX.
        struct RectanglesCall
        {
            bjit::guest::Address Return;
            std::uint32_t Offset;
            std::uint32_t Count;
            GPointer<SpriteRect> UV;
        };

        // Fits box around the image's ink, centred, as large as the line is high.
        void fit(SpriteRect& box, const SpriteRect& ink)
        {
            const float width = ink.Right - ink.Left;
            const float height = ink.Bottom - ink.Top;
            const float scale = ImageScale * (box.Bottom - box.Top) / std::max({ 1.f / PromptAtlas::Side, width, height });
            const float x = .5f * (box.Left + box.Right);
            const float y = .5f * (box.Top + box.Bottom);
            box = { x - .5f * width * scale, y - .5f * height * scale, x + .5f * width * scale, y + .5f * height * scale };
        }

        // Binds material to the 2D drawing, drawing what it holds first.
        void bind(bjit::guest::Address material)
        {
            if (*black::Batch2D::vertexCount != 0)
            {
                black::Batch2D::flush();
            }
            *black::Draw2D::material = material;
            black::Draw2D::applyMaterial();
        }
    }

    bool InlineRenderer::install(HookGroup& hooks, HUDPlacement& hud)
    {
        constexpr std::array Sites = { TextRectangles };
        if (!black::Draw2D::text || !black::Batch2D::texturedRectangles || !black::Pickups::layOutLine || !black::Batch2D::flush || !black::Draw2D::applyMaterial)
        {
            Logger::warn("interface: inline prompt artwork disabled: 2D text drawing not found");
            return false;
        }
        if (!m_Atlas.loaded() || !game::present(game::CodeSearch(*runner().Recompiler), "the prompts' artwork in text", Sites))
        {
            return false;
        }
        hooks.hookFunction(black::Draw2D::text, [this](bjit::guest::CallFrame& frame)
        {
            text(frame, false);
        });
        hooks.hookFunction(black::Pickups::layOutLine, [this](bjit::guest::CallFrame& frame)
        {
            text(frame, true);
        });
        hud.setTexturedBatch([this](bjit::guest::CallFrame& frame, const std::function<void()>& draw)
        {
            return rectangles(frame, draw);
        });
        return true;
    }

    void InlineRenderer::text(bjit::guest::CallFrame& frame, bool pickup)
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
            s_Pickup = false;
        }
        if (!source || !characters)
        {
            frame.CallOriginal();
            return;
        }
        const std::u16string_view string(characters.get());
        if (!InlineFont::containsArt(string))
        {
            frame.CallOriginal();
            return;
        }
        std::unique_ptr<InlineFont> font;
        {
            std::scoped_lock lock(m_Mutex);
            if (!m_Fonts.empty())
            {
                font = std::move(m_Fonts.back());
                m_Fonts.pop_back();
            }
        }
        if (!font)
        {
            font = std::make_unique<InlineFont>();
        }
        if (font->prepare(source, string, pickup))
        {
            if (pickup)
            {
                *font->run() = *run;
                font->run()->Face = font->face();
                layout.Run = font->run();
                frame.CallOriginal();
                layout.Run = run;
                s_Pickup = frame.GetRegister(bjit::guest::Register::EAX) != 0;
            }
            else
            {
                const bool prior = std::exchange(s_Inline, true);
                draw.Face = font->face();
                frame.CallOriginal();
                draw.Face = source;
                s_Inline = prior;
            }
        }
        else
        {
            frame.CallOriginal();
        }
        std::scoped_lock lock(m_Mutex);
        m_Fonts.push_back(std::move(font));
    }

    bool InlineRenderer::rectangles(bjit::guest::CallFrame& frame, const std::function<void()>& draw)
    {
        if (!s_Inline && !s_Pickup)
        {
            return false;
        }
        RectanglesCall& call = *GPointer<RectanglesCall>(frame.GetRegister(bjit::guest::Register::ESP));
        const GPointer<SpriteRect> points(frame.GetRegister(bjit::guest::Register::EAX));
        const bool pickup = s_Pickup && points.address() == black::Pickups::positions.address() && call.UV.address() == black::Pickups::coordinates.address();
        if (!pickup && !(s_Inline && call.Return == bjit::guest::Address{ TextRectanglesReturn }))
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
            frame.GetRegister(bjit::guest::Register::EAX) = (points + first).address();
            frame.GetRegister(bjit::guest::Register::ECX) = colour;
            frame.GetRegister(bjit::guest::Register::EDX) = edx;
            call.UV = data.UV + first;
            call.Count = count;
            draw();
        };
        GPointer<TextureHeader> texture;
        const bjit::guest::Address previous = *black::Draw2D::material;
        std::uint32_t start = 0;
        for (std::uint32_t index = 0; index < data.Count; ++index)
        {
            SpriteRect& uv = data.UV[index];
            const std::int32_t image = InlineFont::image(uv);
            if (image < 0)
            {
                continue;
            }
            if (!texture && !(texture = m_Atlas.texture()))
            {
                break;
            }
            submit(start, index - start);
            const SpriteRect savedUV = uv;
            const SpriteRect savedPoints = points[index];
            const SpriteRect& ink = m_Atlas.ink(static_cast<std::uint32_t>(image));
            if (pickup)
            {
                uv = ink;
                fit(points[index], ink);
            }
            else
            {
                const float x = static_cast<float>(image % PromptAtlas::Grid) / PromptAtlas::Grid;
                const float y = static_cast<float>(image / PromptAtlas::Grid) / PromptAtlas::Grid;
                uv = { x, y, x + 1.f / PromptAtlas::Grid, y + 1.f / PromptAtlas::Grid };
            }
            bind(texture.address());
            submit(index, 1);
            bind(previous);
            uv = savedUV;
            points[index] = savedPoints;
            start = index + 1;
        }
        if (start == 0)
        {
            frame.GetRegister(bjit::guest::Register::EAX) = points.address();
            return false;
        }
        submit(start, data.Count - start);
        call = data;
        return true;
    }
}
