#include <blackout/interface/GameCanvas.hpp>

#include <blackout/Runner.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/interface/Draw2D.hpp>
#include <blackout/interface/HUDLayout.hpp>
#include <blackout/interface/HUDPlacement.hpp>

#include <blackout/GAllocator.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace blackout::interface
{
    namespace
    {
        constexpr float Lines = 480.f;
        constexpr float Wide = 16.f / 9.f;
        constexpr float Narrow = 4.f / 3.f;

        // The next character of text, UTF-8, which it moves past; U+FFFD where it is not
        // UTF-8.
        char32_t next(std::string_view& text) noexcept
        {
            const auto lead = static_cast<unsigned char>(text.front());
            const std::size_t length = lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2
                                                     : (lead >> 4) == 0xE   ? 3
                                                     : (lead >> 3) == 0x1E  ? 4
                                                                            : 0;
            if (length == 0 || length > text.size())
            {
                text.remove_prefix(1);
                return U'�';
            }
            char32_t code = length == 1 ? lead : lead & (0x7F >> length);
            for (std::size_t index = 1; index < length; ++index)
            {
                code = (code << 6) | (static_cast<unsigned char>(text[index]) & 0x3F);
            }
            text.remove_prefix(length);
            return code;
        }
    }

    GameCanvas::GameCanvas(const GSymbolTable& symbols, PromptAtlas& atlas, HUDPlacement& hud) :
        m_Atlas(atlas),
        m_HUD(hud),
        m_Begin(symbols.function<void()>("Draw2D::begin")),
        m_End(symbols.function<void()>("Draw2D::end")),
        m_Text(symbols.function<void(GPointer<const ui::Font>, GPointer<const char16_t>, float, float, float, GPointer<const Colour>)>("Draw2D::text")),
        m_Rectangles(symbols.function<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>("Batch2D::texturedRectangles")),
        m_Strip(symbols.function<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)>("Batch2D::texturedStrip"))
    {
        constexpr std::array sites = { draw2d::FlushBatch, draw2d::ApplyMaterial, draw2d::SolidRectangle };
        m_Available = m_Begin && m_End && m_Text && m_Rectangles && m_Strip && game::present(game::CodeSearch(*runner().Recompiler), "the runtime's 2D drawing", sites);
    }

    std::array<std::uint32_t, 2> GameCanvas::viewport() noexcept
    {
        const layout::Viewport& view = layout::Viewport::current();
        return { view.Width, view.Height };
    }

    float GameCanvas::aspect() noexcept
    {
        const layout::Display* const display = layout::Display::current();
        return display && display->Wide ? Wide : Narrow;
    }

    bool GameCanvas::prepare()
    {
        const auto [width, height] = viewport();
        if (!m_Available || width == 0 || height == 0)
        {
            return false;
        }
        if (!m_Scratch)
        {
            m_Scratch = GAllocator::allocate<Scratch>();
        }
        if (!m_Scratch)
        {
            return false;
        }
        m_Scratch->Origin = {};
        m_Unit = static_cast<float>(height) / Lines;
        m_Narrow = static_cast<float>(width) / static_cast<float>(height) / aspect();
        return true;
    }

    void GameCanvas::bind(bjit::Address material)
    {
        GPointer<bjit::Address> current(draw2d::Material);
        if (*current == material)
        {
            return;
        }
        if (*GPointer<const std::uint32_t>(draw2d::VertexCount) != 0)
        {
            GFunction<void()>(draw2d::FlushBatch.Address)();
        }
        *current = material;
        *GPointer<bjit::Address>(draw2d::AppliedMaterial) = material;
        GFunction<void()>(draw2d::ApplyMaterial.Address)();
    }

    bool GameCanvas::begin()
    {
        m_Font = *GPointer<const GPointer<ui::Font>>(draw2d::TextFont);
        if (!m_Font || !prepare())
        {
            return false;
        }
        m_HUD.setRuntimePass(true);
        m_Begin();
        m_FontScale = m_Font->ScaleX;
        m_Font->ScaleX *= m_Narrow;
        return true;
    }

    void GameCanvas::end()
    {
        m_Font->ScaleX = m_FontScale;
        if (*GPointer<const std::uint32_t>(draw2d::VertexCount) != 0)
        {
            GFunction<void()>(draw2d::FlushBatch.Address)();
        }
        m_End();
        m_HUD.setRuntimePass(false);
        *GPointer<bjit::Address>(draw2d::Material) = 0;
        GFunction<void()>(draw2d::ApplyMaterial.Address)();
    }

    void GameCanvas::drawInMovie(const std::function<void()>& draw)
    {
        m_Font = *GPointer<const GPointer<ui::Font>>(draw2d::TextFont);
        if (!m_Font || !prepare())
        {
            return;
        }
        const bjit::Address material = *GPointer<const bjit::Address>(draw2d::Material);
        const float scale = m_Font->ScaleX;
        m_Font->ScaleX *= m_Narrow;
        bind(0);
        draw();
        m_Font->ScaleX = scale;
        if (*GPointer<const std::uint32_t>(draw2d::VertexCount) != 0)
        {
            GFunction<void()>(draw2d::FlushBatch.Address)();
        }
        bind(material);
    }

    std::size_t GameCanvas::convert(std::string_view text)
    {
        std::array<char16_t, 512>& buffer = m_Scratch->Text;
        std::size_t count = 0;
        while (!text.empty() && count + 2 < buffer.size())
        {
            const char32_t code = next(text);
            if (code >= 0x10000)
            {
                buffer[count++] = static_cast<char16_t>(0xD800 + ((code - 0x10000) >> 10));
                buffer[count++] = static_cast<char16_t>(0xDC00 + ((code - 0x10000) & 0x3FF));
            }
            else
            {
                buffer[count++] = static_cast<char16_t>(code);
            }
        }
        buffer[count] = 0;
        return count;
    }

    float GameCanvas::measure(std::string_view text, float size)
    {
        if (!m_Font || !m_Scratch)
        {
            return 0.f;
        }
        const std::size_t count = convert(text);
        float advance = 0.f;
        for (std::size_t index = 0; index < count; ++index)
        {
            if (const GPointer<const ui::Glyph> glyph = m_Font->glyph(m_Scratch->Text[index]))
            {
                advance += glyph->Advance;
            }
        }
        return advance * m_Font->ScaleX * size / m_Narrow;
    }

    void GameCanvas::text(std::string_view text, float x, float y, float size, Colour colour, bool shadow)
    {
        if (convert(text) == 0)
        {
            return;
        }
        const GPointer<const char16_t> characters(m_Scratch.address() + offsetof(Scratch, Text));
        const GPointer<const Colour> tint(m_Scratch.address() + offsetof(Scratch, Tint));
        for (int pass = shadow ? 1 : 0; pass >= 0; --pass)
        {
            const auto offset = static_cast<float>(pass);
            m_Scratch->Tint = pass != 0 ? Colour{ 0.f, 0.f, 0.f, colour[3] } : colour;
            m_Text(m_Font, characters, (x + offset) * m_Unit * m_Narrow, (y + offset) * m_Unit, size * m_Unit, tint);
        }
    }

    void GameCanvas::rectangle(float x, float y, float width, float height, Colour colour)
    {
        m_Scratch->Position = { x * m_Unit * m_Narrow, y * m_Unit, width * m_Unit * m_Narrow, height * m_Unit };
        m_Scratch->Tint = colour;
        GFunction<void(GPointer<Scratch>)>(draw2d::SolidRectangle.Address)(m_Scratch);
    }

    void GameCanvas::sprite(std::uint32_t image, float x, float y, float width, float height, float opacity)
    {
        const GPointer<TextureHeader> texture = image != 0 && image <= PromptAtlas::Count ? m_Atlas.texture() : nullptr;
        if (!texture)
        {
            return;
        }
        const std::uint32_t index = image - 1;
        constexpr float tile = 1.f / PromptAtlas::Grid;
        const float u = static_cast<float>(index % PromptAtlas::Grid) * tile;
        const float v = static_cast<float>(index / PromptAtlas::Grid) * tile;
        const SpriteRect& ink = m_Atlas.ink(index);
        x += width * (.5f - (.5f * (ink.Left + ink.Right) - u) / tile);
        y += height * (.5f - (.5f * (ink.Top + ink.Bottom) - v) / tile);
        const float across = m_Unit * m_Narrow;
        m_Scratch->Position = { x * across, y * m_Unit, (x + width) * across, (y + height) * m_Unit };
        m_Scratch->UV = { u, v, u + tile, v + tile };
        m_Scratch->Tint = { 1.f, 1.f, 1.f, opacity };
        bind(texture.address());
        const bjit::Address scratch = m_Scratch.address();
        m_Rectangles.withRegisters({ { bjit::Register::EAX, scratch + static_cast<std::uint32_t>(offsetof(Scratch, Position)) }, { bjit::Register::ECX, scratch + static_cast<std::uint32_t>(offsetof(Scratch, Tint)) } }, GPointer<const std::array<float, 2>>(scratch + offsetof(Scratch, Origin)), 1, GPointer<const float>(scratch + offsetof(Scratch, UV)));
    }

    void GameCanvas::line(float x, float y, float toX, float toY, Colour colour, float width)
    {
        const float dx = toX - x;
        const float dy = toY - y;
        const float length = std::hypot(dx, dy);
        if (!(length > 0.f && width > 0.f))
        {
            return;
        }
        if (dx == 0.f)
        {
            rectangle(x - width * .5f, std::min(y, toY), width, length, colour);
            return;
        }
        const float nx = -dy * width * .5f / length;
        const float ny = dx * width * .5f / length;
        triangle(x + nx, y + ny, x - nx, y - ny, toX + nx, toY + ny, colour);
        triangle(x - nx, y - ny, toX - nx, toY - ny, toX + nx, toY + ny, colour);
    }

    void GameCanvas::triangle(float x, float y, float bx, float by, float cx, float cy, Colour colour)
    {
        const float across = m_Unit * m_Narrow;
        m_Scratch->Triangle = { x * across, y * m_Unit, bx * across, by * m_Unit, cx * across, cy * m_Unit };
        m_Scratch->TriangleUV = {};
        m_Scratch->Tint = colour;
        bind(0);
        const bjit::Address scratch = m_Scratch.address();
        m_Strip.withRegisters({ { bjit::Register::EAX, scratch + static_cast<std::uint32_t>(offsetof(Scratch, Triangle)) }, { bjit::Register::ECX, scratch + static_cast<std::uint32_t>(offsetof(Scratch, Tint)) } }, GPointer<const std::array<float, 2>>(scratch + offsetof(Scratch, Origin)), 3, GPointer<const float>(scratch + offsetof(Scratch, TriangleUV)));
    }
}
