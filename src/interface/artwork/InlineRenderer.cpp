#include <blackout/interface/artwork/InlineRenderer.hpp>

#include <blackout/Runner.hpp>
#include <blackout/game/Address.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>
#include <blackout/interface/Draw2D.hpp>
#include <blackout/interface/HUDPlacement.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/HookGroup.hpp>
#include <blackout/Logger.hpp>

#include <bjit/HostCall.hpp>

#include <array>
#include <utility>

namespace blackout::interface
{
    namespace
    {
        // The pickups' line layout: int (placement, run), cdecl, the run's font and text at
        // its start; lays the line out into Positions and Coordinates, which the HUD keeps
        // for the line's shadow and its face, and returns whether it did.
        constexpr game::CodeSite PickupLayout = { 0x0012C6F0, "55 8B EC 81 EC B4 00 00 00 8B 4D 0C 8B 51 04 53 56 33 F6 66 8B 32" };
        // Draw2D::text drawing its rectangles: call Batch2D::texturedRectangles; movss.
        constexpr game::CodeSite TextRectangles = { 0x000D987B, "E8 ? ? ? ? F3 0F 10 45 F8 F3 0F 10 4D A0" };
        constexpr game::Address TextRectanglesReturn = { 0x000D9880 };
        constexpr game::Address PickupPositions = { 0x002EDB00 };
        constexpr game::Address PickupCoordinates = { 0x002EEAE0 };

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
            bjit::Address Return;
            GPointer<const ui::Font> Face;
            GPointer<const char16_t> Text;
        };

        struct LayoutCall
        {
            bjit::Address Return;
            std::uint32_t Placement;
            GPointer<InlineFont::Run> Run;
        };

        // Batch2D::texturedRectangles' stack: (offset, count, uv), cdecl, the corners in EAX.
        struct RectanglesCall
        {
            bjit::Address Return;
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
        void bind(bjit::Address material)
        {
            if (*GPointer<const std::uint32_t>(draw2d::VertexCount) != 0)
            {
                GFunction<void()>(draw2d::FlushBatch.Address)();
            }
            *GPointer<bjit::Address>(draw2d::Material) = material;
            GFunction<void()>(draw2d::ApplyMaterial.Address)();
        }
    }

    bool InlineRenderer::install(HookGroup& hooks, const GSymbolTable& symbols, HUDPlacement& hud)
    {
        constexpr std::array sites = { PickupLayout, TextRectangles, draw2d::FlushBatch, draw2d::ApplyMaterial };
        const GSymbol* const text = symbols.find("Draw2D::text");
        if (!text || !symbols.find("Batch2D::texturedRectangles"))
        {
            Logger::warn("interface: inline prompt artwork disabled: Draw2D::text or Batch2D::texturedRectangles not named");
            return false;
        }
        if (!m_Atlas.loaded() || !game::present(game::CodeSearch(*runner().Recompiler), "the prompts' artwork in text", sites))
        {
            return false;
        }
        using bjit::CallingConvention;
        hooks.hookFunction(*text, [this](bjit::CallFrame& frame)
        {
            this->text(frame, false);
        }, CallingConvention::Stdcall, 6);
        hooks.hookFunction(PickupLayout.Address, [this](bjit::CallFrame& frame)
        {
            this->text(frame, true);
        }, CallingConvention::Cdecl, 2);
        hud.setTexturedBatch([this](bjit::CallFrame& frame, const std::function<void()>& draw)
        {
            return rectangles(frame, draw);
        });
        return true;
    }

    void InlineRenderer::text(bjit::CallFrame& frame, bool pickup)
    {
        const bjit::Address stack = frame.registerValue(bjit::Register::ESP);
        TextCall& draw = *GPointer<TextCall>(stack);
        LayoutCall& layout = *GPointer<LayoutCall>(stack);
        const GPointer<InlineFont::Run> run = pickup ? layout.Run : nullptr;
        const GPointer<const ui::Font> source = pickup ? (run ? run->Face : nullptr) : draw.Face;
        const GPointer<const char16_t> characters = pickup ? (run ? run->String : nullptr) : draw.Text;
        if (pickup)
        {
            s_Pickup = false;
        }
        if (!source || !characters)
        {
            frame.callOriginal();
            return;
        }
        const std::u16string_view string(characters.get());
        if (!InlineFont::containsArt(string))
        {
            frame.callOriginal();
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
                frame.callOriginal();
                layout.Run = run;
                s_Pickup = frame.registerValue(bjit::Register::EAX) != 0;
            }
            else
            {
                const bool prior = std::exchange(s_Inline, true);
                draw.Face = font->face();
                frame.callOriginal();
                draw.Face = source;
                s_Inline = prior;
            }
        }
        else
        {
            frame.callOriginal();
        }
        std::scoped_lock lock(m_Mutex);
        m_Fonts.push_back(std::move(font));
    }

    bool InlineRenderer::rectangles(bjit::CallFrame& frame, const std::function<void()>& draw)
    {
        if (!s_Inline && !s_Pickup)
        {
            return false;
        }
        RectanglesCall& call = *GPointer<RectanglesCall>(frame.registerValue(bjit::Register::ESP));
        const GPointer<SpriteRect> points(frame.registerValue(bjit::Register::EAX));
        const bool pickup = s_Pickup && points.address() == bjit::Address{ PickupPositions } && call.UV.address() == bjit::Address{ PickupCoordinates };
        if (!pickup && !(s_Inline && call.Return == bjit::Address{ TextRectanglesReturn }))
        {
            return false;
        }
        const RectanglesCall data = call;
        // Each part is drawn as the call was made: the colour is in ECX, which the drawing
        // does not keep, nor EDX.
        const std::uint32_t colour = frame.registerValue(bjit::Register::ECX);
        const std::uint32_t edx = frame.registerValue(bjit::Register::EDX);
        const auto submit = [&](std::uint32_t first, std::uint32_t count)
        {
            if (count == 0)
            {
                return;
            }
            frame.registerValue(bjit::Register::EAX) = (points + first).address();
            frame.registerValue(bjit::Register::ECX) = colour;
            frame.registerValue(bjit::Register::EDX) = edx;
            call.UV = data.UV + first;
            call.Count = count;
            draw();
        };
        GPointer<TextureHeader> texture;
        const bjit::Address previous = *GPointer<const bjit::Address>(draw2d::Material);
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
            frame.registerValue(bjit::Register::EAX) = points.address();
            return false;
        }
        submit(start, data.Count - start);
        call = data;
        return true;
    }
}
