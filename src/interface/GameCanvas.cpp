#include <foundry/interface/GameCanvas.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/interface/Draw2D.hpp>
#include <foundry/interface/HUDLayout.hpp>
#include <foundry/interface/HUDPlacement.hpp>
#include <foundry/text/Utf8.hpp>

#include <foundry/GAllocator.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace foundry::interface
{
    namespace
    {
        constexpr float Lines = 480.f;
        constexpr float Wide = 16.f / 9.f;
        constexpr float Narrow = 4.f / 3.f;

        // The Xbox's D3DTSS_ADDRESSU and D3DTSS_ADDRESSV, and its D3DTADDRESS_CLAMP: a
        // texture's edge texels drawn up to its edges, as Apt draws its bitmaps (0xC676D), so
        // that filtering takes nothing from the opposite edge of a page.
        constexpr std::array<std::uint32_t, 2> AddressStates = { 0, 1 };
        constexpr std::uint32_t Clamp = 3;
        constexpr std::uint32_t StageStride = 4;

        // The Xbox's D3DRS_ZFUNC, D3DRS_ZWRITEENABLE and D3DRS_COLORWRITEENABLE, and its
        // D3DCMP_LESSEQUAL and D3DCMP_ALWAYS, as Apt's masks set them (0xD4D50, 0xD4DE0).
        constexpr std::uint32_t DepthFunction = 0x39;
        constexpr std::uint32_t DepthWrite = 0x40;
        constexpr std::uint32_t ColourWrite = 0x43;
        constexpr std::uint32_t LessEqual = 0x203;
        constexpr std::uint32_t Always = 0x207;
        // Apt's depths: what it clears the 2D drawing's depth to (0x29610C) and its first
        // mask's, (1 + 1.2 - 0.1) * 0.01001 of the 24-bit range (0xDA3B8).
        constexpr float DepthUnit = 0.0100100096f * 16777215.f;
        constexpr float ClearedDepth = 0.9f * DepthUnit;
        constexpr float MaskDepth = 2.1f * DepthUnit;
        constexpr GameCanvas::Colour Opaque = { 1.f, 1.f, 1.f, 1.f };
    }

    GameCanvas::GameCanvas(PromptAtlas& atlas, HUDPlacement& hud) :
        m_Atlas(atlas),
        m_HUD(hud),
        m_Available(black::Draw2D::begin && black::Draw2D::end && black::Draw2D::text && black::Draw2D::applyMaterial && black::Draw2D::solidRectangle && black::Batch2D::flush && black::Batch2D::texturedRectangles && black::Batch2D::texturedStrip && black::Draw2D::stageStates && black::Draw2D::stageStateChanged && black::Draw2D::stageStateChanges && black::Draw2D::stageStateChangeCount && black::Draw2D::renderStates && black::Draw2D::renderStateChanged && black::Draw2D::renderStateChanges && black::Draw2D::renderStateChangeCount && black::Batch2D::depth)
    {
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
        const GPointer<bjit::Address> current = black::Draw2D::material.pointer();
        if (*current == material)
        {
            return;
        }
        if (*black::Batch2D::vertexCount != 0)
        {
            black::Batch2D::flush();
        }
        *current = material;
        *black::Draw2D::appliedMaterial = material;
        black::Draw2D::applyMaterial();
    }

    std::array<std::uint32_t, 2> GameCanvas::address(std::array<std::uint32_t, 2> modes)
    {
        if (*black::Batch2D::vertexCount != 0)
        {
            black::Batch2D::flush();
        }
        std::array<std::uint32_t, 2> previous = {};
        for (std::size_t axis = 0; axis < AddressStates.size(); axis++)
        {
            // The first stage's.
            const std::uint32_t index = AddressStates[axis] * StageStride;
            std::uint32_t& value = black::Draw2D::stageStates[index];
            previous[axis] = value;
            if (value == modes[axis])
            {
                continue;
            }
            std::uint32_t& changed = black::Draw2D::stageStateChanged[index];
            if (changed == 0)
            {
                std::uint32_t& count = black::Draw2D::stageStateChangeCount[0];
                black::Draw2D::stageStateChanges[count * StageStride] = AddressStates[axis];
                count++;
                changed = 1;
            }
            value = modes[axis];
        }
        black::Draw2D::applyMaterial();
        return previous;
    }

    void GameCanvas::setRenderState(std::uint32_t state, std::uint32_t value)
    {
        std::uint32_t& current = black::Draw2D::renderStates[state];
        if (current == value)
        {
            return;
        }
        std::uint32_t& changed = black::Draw2D::renderStateChanged[state];
        if (changed == 0)
        {
            std::uint32_t& count = *black::Draw2D::renderStateChangeCount;
            black::Draw2D::renderStateChanges[count] = state;
            count++;
            changed = 1;
        }
        current = value;
    }

    void GameCanvas::quad(const ClipBox& box)
    {
        triangle(box.Left, box.Top, box.Right, box.Top, box.Left, box.Bottom, Opaque);
        triangle(box.Right, box.Top, box.Right, box.Bottom, box.Left, box.Bottom, Opaque);
        if (*black::Batch2D::vertexCount != 0)
        {
            black::Batch2D::flush();
        }
    }

    void GameCanvas::pushClip(float x, float y, float width, float height)
    {
        if (!m_InPass)
        {
            return;
        }
        m_Clips.push_back({ x, y, x + width, y + height });
        mask();
    }

    void GameCanvas::popClip()
    {
        if (!m_InPass || m_Clips.empty())
        {
            return;
        }
        m_Clips.pop_back();
        mask();
    }

    void GameCanvas::mask()
    {
        if (*black::Batch2D::vertexCount != 0)
        {
            black::Batch2D::flush();
        }
        if (!m_Unclipped)
        {
            m_Unclipped = UnclippedState{ black::Draw2D::renderStates[DepthFunction], black::Draw2D::renderStates[DepthWrite], black::Draw2D::renderStates[ColourWrite], *black::Batch2D::depth };
        }
        const UnclippedState& unclipped = *m_Unclipped;
        if (m_Clips.empty())
        {
            setRenderState(DepthFunction, unclipped.DepthTest);
            setRenderState(DepthWrite, unclipped.DepthWrite);
            setRenderState(ColourWrite, unclipped.ColourWrite);
            *black::Batch2D::depth = unclipped.Depth;
            black::Draw2D::applyMaterial();
            m_Unclipped.reset();
            return;
        }
        // Depth back to Apt's cleared depth under the whole viewport, then the clips' part in
        // common at the mask's, which what follows passes only where it equals or exceeds.
        setRenderState(DepthFunction, Always);
        setRenderState(DepthWrite, 1);
        setRenderState(ColourWrite, 0);
        black::Draw2D::applyMaterial();
        *black::Batch2D::depth = ClearedDepth;
        quad({ 0.f, 0.f, width(), 480.f });
        ClipBox common = m_Clips.front();
        for (const ClipBox& clip : m_Clips)
        {
            common = { std::max(common.Left, clip.Left), std::max(common.Top, clip.Top), std::min(common.Right, clip.Right), std::min(common.Bottom, clip.Bottom) };
        }
        *black::Batch2D::depth = MaskDepth;
        if (common.Left < common.Right && common.Top < common.Bottom)
        {
            quad(common);
        }
        setRenderState(DepthWrite, 0);
        setRenderState(ColourWrite, unclipped.ColourWrite);
        setRenderState(DepthFunction, LessEqual);
        black::Draw2D::applyMaterial();
    }

    void GameCanvas::endClips()
    {
        if (!m_Clips.empty())
        {
            m_Clips.clear();
            mask();
        }
    }

    bool GameCanvas::begin()
    {
        m_Font = *black::Draw2D::textFont;
        if (!m_Font || !prepare())
        {
            return false;
        }
        m_HUD.setRuntimePass(true);
        black::Draw2D::begin();
        m_Addressing = address({ Clamp, Clamp });
        m_FontScale = m_Font->ScaleX;
        m_Font->ScaleX *= m_Narrow;
        m_InPass = true;
        return true;
    }

    void GameCanvas::end()
    {
        m_Font->ScaleX = m_FontScale;
        m_InPass = false;
        if (*black::Batch2D::vertexCount != 0)
        {
            black::Batch2D::flush();
        }
        endClips();
        address(m_Addressing);
        black::Draw2D::end();
        m_HUD.setRuntimePass(false);
        *black::Draw2D::material = 0;
        black::Draw2D::applyMaterial();
    }

    void GameCanvas::drawInMovie(const std::function<void()>& draw)
    {
        m_Font = *black::Draw2D::textFont;
        if (!m_Font || !prepare())
        {
            return;
        }
        const bjit::Address material = *black::Draw2D::material;
        const float scale = m_Font->ScaleX;
        m_FontScale = scale;
        m_Font->ScaleX *= m_Narrow;
        m_InPass = true;
        bind(0);
        const std::array<std::uint32_t, 2> addressing = address({ Clamp, Clamp });
        draw();
        m_InPass = false;
        m_Font->ScaleX = scale;
        endClips();
        address(addressing);
        bind(material);
    }

    std::size_t GameCanvas::convert(std::string_view text)
    {
        std::array<char16_t, 512>& buffer = m_Scratch->Text;
        std::size_t count = 0;
        while (!text.empty() && count + 2 < buffer.size())
        {
            const char32_t code = text::nextCodePoint(text);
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

    GPointer<ui::Font> GameCanvas::font(std::uint32_t address) const noexcept
    {
        if (address != 0)
        {
            return GPointer<ui::Font>(address);
        }
        return m_InPass ? m_Font : *black::Draw2D::textFont;
    }

    float GameCanvas::ownScale(GPointer<ui::Font> font) const noexcept
    {
        // Within a pass the pass's font is narrowed for drawing; its own scale is the one in
        // units.
        return m_InPass && font == m_Font ? m_FontScale : font->ScaleX;
    }

    ui::scene::CapitalBand GameCanvas::capitals(float size, std::uint32_t address) const
    {
        constexpr std::uint16_t Capital = u'H';
        const GPointer<ui::Font> font = this->font(address);
        const GPointer<const ui::Glyph> glyph = font ? font->glyph(Capital) : nullptr;
        if (!glyph || glyph->Code != Capital)
        {
            return { 0.f, size };
        }
        const float scale = font->ScaleY * size;
        return { glyph->Top * scale, glyph->Height * scale };
    }

    float GameCanvas::measure(std::string_view text, float size, std::uint32_t address)
    {
        const GPointer<ui::Font> font = this->font(address);
        if (!font)
        {
            return 0.f;
        }
        if (!m_Scratch)
        {
            m_Scratch = GAllocator::allocate<Scratch>();
            if (!m_Scratch)
            {
                return 0.f;
            }
        }
        const std::size_t count = convert(text);
        float advance = 0.f;
        for (std::size_t index = 0; index < count; ++index)
        {
            if (const GPointer<const ui::Glyph> glyph = font->glyph(m_Scratch->Text[index]))
            {
                advance += glyph->Advance;
            }
        }
        return advance * ownScale(font) * size;
    }

    void GameCanvas::text(std::string_view text, float x, float y, float size, Colour colour, bool shadow, std::uint32_t address)
    {
        const GPointer<ui::Font> font = this->font(address);
        if (!font || convert(text) == 0)
        {
            return;
        }
        // The pass's font is narrowed already; another is narrowed while it draws.
        const float scale = font->ScaleX;
        if (font != m_Font)
        {
            font->ScaleX = scale * m_Narrow;
        }
        const GPointer<const char16_t> characters(m_Scratch.address() + offsetof(Scratch, Text));
        const GPointer<const Colour> tint(m_Scratch.address() + offsetof(Scratch, Tint));
        for (int pass = shadow ? 1 : 0; pass >= 0; --pass)
        {
            const auto offset = static_cast<float>(pass);
            m_Scratch->Tint = pass != 0 ? Colour{ 0.f, 0.f, 0.f, colour[3] } : colour;
            black::Draw2D::text(font, characters, (x + offset) * m_Unit * m_Narrow, (y + offset) * m_Unit, size * m_Unit, tint);
        }
        font->ScaleX = scale;
    }

    void GameCanvas::rectangle(float x, float y, float width, float height, Colour colour)
    {
        m_Scratch->Position = { x * m_Unit * m_Narrow, y * m_Unit, width * m_Unit * m_Narrow, height * m_Unit };
        m_Scratch->Tint = colour;
        black::Draw2D::solidRectangle(m_Scratch.as<const float>());
    }

    std::optional<GameCanvas::AtlasImage> GameCanvas::atlasImage(std::uint32_t image)
    {
        const GPointer<TextureHeader> texture = image != 0 && image <= PromptAtlas::Count ? m_Atlas.texture() : nullptr;
        if (!texture)
        {
            return std::nullopt;
        }
        const std::uint32_t index = image - 1;
        constexpr float tile = 1.f / PromptAtlas::Grid;
        const float u = static_cast<float>(index % PromptAtlas::Grid) * tile;
        const float v = static_cast<float>(index / PromptAtlas::Grid) * tile;
        const SpriteRect& ink = m_Atlas.ink(index);
        return AtlasImage{ texture.address(), { u, v, u + tile, v + tile }, .5f - (.5f * (ink.Left + ink.Right) - u) / tile, .5f - (.5f * (ink.Top + ink.Bottom) - v) / tile };
    }

    void GameCanvas::sprite(std::uint32_t image, float x, float y, float width, float height, float opacity)
    {
        const std::optional<AtlasImage> found = atlasImage(image);
        if (!found)
        {
            return;
        }
        x += width * found->ShiftX;
        y += height * found->ShiftY;
        const float across = m_Unit * m_Narrow;
        m_Scratch->Position = { x * across, y * m_Unit, (x + width) * across, (y + height) * m_Unit };
        m_Scratch->UV = { found->Cell.Left, found->Cell.Top, found->Cell.Right, found->Cell.Bottom };
        m_Scratch->Tint = { 1.f, 1.f, 1.f, opacity };
        bind(found->Texture);
        const bjit::Address scratch = m_Scratch.address();
        black::Batch2D::texturedRectangles(GPointer<const float>(scratch + offsetof(Scratch, Position)), GPointer<const float>(scratch + offsetof(Scratch, Tint)), GPointer<const std::array<float, 2>>(scratch + offsetof(Scratch, Origin)), 1, GPointer<const float>(scratch + offsetof(Scratch, UV)));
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

    void GameCanvas::texturedTriangle(std::uint32_t texture, const std::array<float, 6>& corners, const std::array<float, 6>& uv, Colour colour)
    {
        const float across = m_Unit * m_Narrow;
        m_Scratch->Triangle = { corners[0] * across, corners[1] * m_Unit, corners[2] * across, corners[3] * m_Unit, corners[4] * across, corners[5] * m_Unit };
        m_Scratch->TriangleUV = uv;
        m_Scratch->Tint = colour;
        bind(texture);
        const bjit::Address scratch = m_Scratch.address();
        black::Batch2D::texturedStrip(GPointer<const float>(scratch + offsetof(Scratch, Triangle)), GPointer<const float>(scratch + offsetof(Scratch, Tint)), GPointer<const std::array<float, 2>>(scratch + offsetof(Scratch, Origin)), 3, GPointer<const float>(scratch + offsetof(Scratch, TriangleUV)));
    }

    void GameCanvas::triangle(float x, float y, float bx, float by, float cx, float cy, Colour colour)
    {
        const float across = m_Unit * m_Narrow;
        m_Scratch->Triangle = { x * across, y * m_Unit, bx * across, by * m_Unit, cx * across, cy * m_Unit };
        m_Scratch->TriangleUV = {};
        m_Scratch->Tint = colour;
        bind(0);
        const bjit::Address scratch = m_Scratch.address();
        black::Batch2D::texturedStrip(GPointer<const float>(scratch + offsetof(Scratch, Triangle)), GPointer<const float>(scratch + offsetof(Scratch, Tint)), GPointer<const std::array<float, 2>>(scratch + offsetof(Scratch, Origin)), 3, GPointer<const float>(scratch + offsetof(Scratch, TriangleUV)));
    }
}
