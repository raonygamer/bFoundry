#include <foundry/interface/GameCanvas.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/black/Draw2D.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/interface/Draw2D.hpp>
#include <foundry/interface/HUDPlacement.hpp>
#include <foundry/text/UTF8.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/Runner.hpp>

#include <foundry/host/Presentation.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/render/FrameSurface.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace foundry::interface
{
    /// Canvas proportions and title drawing states used for texture addressing and clipping.
    namespace
    {
        constexpr float Lines = 480.f;      ///< The canvas's height, in units: the game's lines.
        constexpr float Wide = 16.f / 9.f;  ///< A widescreen TV's shape.
        constexpr float Narrow = 4.f / 3.f; ///< Any other TV's shape.

        /// The Xbox's D3DTSS_ADDRESSU and D3DTSS_ADDRESSV.
        ///
        /// @note With Clamp, a texture's edge texels drawn up to its edges, as Apt draws its
        ///       bitmaps (0xC676D), so that filtering takes nothing from the opposite edge of a
        ///       page.
        constexpr std::array<std::uint32_t, 2> AddressStates = { 0, 1 };
        constexpr std::uint32_t Clamp = 3; ///< The Xbox's D3DTADDRESS_CLAMP.
        /// How many of the game's stage state entries a texture stage's take.
        constexpr std::uint32_t StageStride = 4;

        /// The Xbox's D3DRS_ZFUNC.
        ///
        /// @note This, DepthWrite, ColourWrite, LessEqual and Always are as Apt's masks set them
        ///       (0xD4D50, 0xD4DE0).
        constexpr std::uint32_t DepthFunction = 0x39;
        constexpr std::uint32_t DepthWrite = 0x40;  ///< The Xbox's D3DRS_ZWRITEENABLE.
        constexpr std::uint32_t ColourWrite = 0x43; ///< The Xbox's D3DRS_COLORWRITEENABLE.
        constexpr std::uint32_t LessEqual = 0x203;  ///< The Xbox's D3DCMP_LESSEQUAL.
        constexpr std::uint32_t Always = 0x207;     ///< The Xbox's D3DCMP_ALWAYS.
        /// Apt's unit of depth, 0.01001 of the 24-bit range.
        ///
        /// @note As Apt's masks reckon their depths (0xDA3B8).
        constexpr float DepthUnit = 0.0100100096f * 16777215.f;
        /// What Apt clears the 2D drawing's depth to.
        ///
        /// @note As at 0x29610C.
        constexpr float ClearedDepth = 0.9f * DepthUnit;
        /// Apt's first mask's depth, (1 + 1.2 - 0.1) units.
        ///
        /// @note As at 0xDA3B8.
        constexpr float MaskDepth = 2.1f * DepthUnit;
        constexpr GameCanvas::Colour Opaque = { 1.f, 1.f, 1.f, 1.f }; ///< White, which leaves what is drawn as it is.
    }

    /// @param tint Linear canvas components.
    /// @return Modulation in the native vertex byte order.
    static std::uint32_t PackedColour(GameCanvas::Colour tint)
    {
        const auto channel = [](float value)
        {
            return static_cast<std::uint32_t>(std::lround(std::clamp(value, 0.f, 1.f) * 255.f));
        };
        return channel(tint[0]) | channel(tint[1]) << 8 | channel(tint[2]) << 16 | channel(tint[3]) << 24;
    }

    GameCanvas::GameCanvas(PromptAtlas& promptAtlas, HUDPlacement& placement) :
        atlas(promptAtlas),
        hud(placement),
        available(black::Draw2D::Begin && black::Draw2D::End && black::Draw2D::Text && black::Draw2D::ApplyMaterial && black::Draw2D::SolidRectangle && black::Batch2D::Flush && black::Batch2D::TexturedRectangles && black::Batch2D::TexturedStrip && black::Draw2D::StageStates && black::Draw2D::StageStateChanged && black::Draw2D::StageStateChanges && black::Draw2D::StageStateChangeCount && black::Draw2D::RenderStates && black::Draw2D::RenderStateChanged && black::Draw2D::RenderStateChanges && black::Draw2D::RenderStateChangeCount && black::Batch2D::Depth)
    {
    }

    GameCanvas::~GameCanvas()
    {
        if (foundry::host::Presentation* const presentation = foundry::GetHost().Presentation; white != 0 && presentation)
        {
            presentation->DestroyNativeImage(white);
        }
    }

    std::array<std::uint32_t, 2> GameCanvas::GetViewport() noexcept
    {
        if (const auto* device = GetHost().Direct3D; device && device->GetFrameSurface())
        {
            constexpr auto Canvas = host::render::FrameSurface::Canvas;
            return { Canvas.Width, Canvas.Height };
        }
        const black::Viewport& view = *black::Display::ActiveViewport;
        return { view.Width, view.Height };
    }

    float GameCanvas::GetAspect() noexcept
    {
        const black::Display* const display = black::Display::Get();
        return display && display->Wide ? Wide : Narrow;
    }

    bool GameCanvas::Prepare()
    {
        const auto [width, height] = GetViewport();
        if (!available || width == 0 || height == 0)
        {
            return false;
        }
        if (!nativeImages)
        {
            if (!scratch)
                scratch = GAllocator::Allocate<Scratch>();
            if (!scratch)
                return false;
            scratch->Origin = {};
        }
        unit = static_cast<float>(height) / Lines;
        narrow = static_cast<float>(width) / static_cast<float>(height) / GetAspect();
        return true;
    }

    void GameCanvas::Bind(bjit::guest::Address material)
    {
        const GPointer<bjit::guest::Address> current = black::Draw2D::Material.GetPointer();
        if (*current == material)
        {
            return;
        }
        if (*black::Batch2D::VertexCount != 0)
        {
            black::Batch2D::Flush();
        }
        *current = material;
        *black::Draw2D::AppliedMaterial = material;
        black::Draw2D::ApplyMaterial();
    }

    std::array<std::uint32_t, 2> GameCanvas::Address(std::array<std::uint32_t, 2> modes)
    {
        if (*black::Batch2D::VertexCount != 0)
        {
            black::Batch2D::Flush();
        }
        std::array<std::uint32_t, 2> previous = {};
        for (std::size_t axis = 0; axis < AddressStates.size(); axis++)
        {
            // The first stage's.
            const std::uint32_t index = AddressStates[axis] * StageStride;
            std::uint32_t& value = black::Draw2D::StageStates[index];
            previous[axis] = value;
            if (value == modes[axis])
            {
                continue;
            }
            std::uint32_t& changed = black::Draw2D::StageStateChanged[index];
            if (changed == 0)
            {
                std::uint32_t& count = black::Draw2D::StageStateChangeCount[0];
                black::Draw2D::StageStateChanges[count * StageStride] = AddressStates[axis];
                count++;
                changed = 1;
            }
            value = modes[axis];
        }
        black::Draw2D::ApplyMaterial();
        return previous;
    }

    void GameCanvas::SetRenderState(std::uint32_t state, std::uint32_t value)
    {
        std::uint32_t& current = black::Draw2D::RenderStates[state];
        if (current == value)
        {
            return;
        }
        std::uint32_t& changed = black::Draw2D::RenderStateChanged[state];
        if (changed == 0)
        {
            std::uint32_t& count = *black::Draw2D::RenderStateChangeCount;
            black::Draw2D::RenderStateChanges[count] = state;
            count++;
            changed = 1;
        }
        current = value;
    }

    void GameCanvas::Quad(const ClipBox& box)
    {
        Triangle(box.Left, box.Top, box.Right, box.Top, box.Left, box.Bottom, Opaque);
        Triangle(box.Right, box.Top, box.Right, box.Bottom, box.Left, box.Bottom, Opaque);
        if (*black::Batch2D::VertexCount != 0)
        {
            black::Batch2D::Flush();
        }
    }

    void GameCanvas::PushClip(float x, float y, float width, float height)
    {
        if (!inPass)
        {
            return;
        }
        FlushNative();
        clips.push_back({ x, y, x + width, y + height });
        Mask();
    }

    void GameCanvas::PopClip()
    {
        if (!inPass || clips.empty())
        {
            return;
        }
        FlushNative();
        clips.pop_back();
        Mask();
    }

    void GameCanvas::Mask()
    {
        if (nativeImages)
            return;
        if (*black::Batch2D::VertexCount != 0)
        {
            black::Batch2D::Flush();
        }
        if (!unclipped)
        {
            unclipped = UnclippedState{ black::Draw2D::RenderStates[DepthFunction], black::Draw2D::RenderStates[DepthWrite], black::Draw2D::RenderStates[ColourWrite], *black::Batch2D::Depth };
        }
        const UnclippedState& saved = *unclipped;
        if (clips.empty())
        {
            SetRenderState(DepthFunction, saved.DepthTest);
            SetRenderState(DepthWrite, saved.DepthWrite);
            SetRenderState(ColourWrite, saved.ColourWrite);
            *black::Batch2D::Depth = saved.Depth;
            black::Draw2D::ApplyMaterial();
            unclipped.reset();
            return;
        }
        // Depth back to Apt's cleared depth under the whole viewport, then the clips' part in
        // common at the mask's, which what follows passes only where it equals or exceeds.
        SetRenderState(DepthFunction, Always);
        SetRenderState(DepthWrite, 1);
        SetRenderState(ColourWrite, 0);
        black::Draw2D::ApplyMaterial();
        *black::Batch2D::Depth = ClearedDepth;
        Quad({ 0.f, 0.f, GetWidth(), 480.f });
        ClipBox common = clips.front();
        for (const ClipBox& clip : clips)
        {
            common = { std::max(common.Left, clip.Left), std::max(common.Top, clip.Top), std::min(common.Right, clip.Right), std::min(common.Bottom, clip.Bottom) };
        }
        *black::Batch2D::Depth = MaskDepth;
        if (common.Left < common.Right && common.Top < common.Bottom)
        {
            Quad(common);
        }
        SetRenderState(DepthWrite, 0);
        SetRenderState(ColourWrite, saved.ColourWrite);
        SetRenderState(DepthFunction, LessEqual);
        black::Draw2D::ApplyMaterial();
    }

    void GameCanvas::EndClips()
    {
        if (!clips.empty())
        {
            clips.clear();
            Mask();
        }
    }

    bool GameCanvas::Begin()
    {
        font = *black::Draw2D::TextFont;
        if (!font || !Prepare())
        {
            return false;
        }
        fontScale = font->ScaleX;
        if (nativeImages)
        {
            inPass = true;
            return true;
        }
        hud.SetRuntimePass(true);
        black::Draw2D::Begin();
        addressing = Address({ Clamp, Clamp });
        font->ScaleX *= narrow;
        inPass = true;
        return true;
    }

    void GameCanvas::End()
    {
        FlushNative();
        inPass = false;
        if (nativeImages)
        {
            clips.clear();
            return;
        }
        font->ScaleX = fontScale;
        if (*black::Batch2D::VertexCount != 0)
        {
            black::Batch2D::Flush();
        }
        EndClips();
        Address(addressing);
        black::Draw2D::End();
        hud.SetRuntimePass(false);
        *black::Draw2D::Material = 0;
        black::Draw2D::ApplyMaterial();
    }

    void GameCanvas::DrawInMovie(const std::function<void()>& draw)
    {
        font = *black::Draw2D::TextFont;
        if (!font || !Prepare())
        {
            return;
        }
        if (nativeImages)
        {
            fontScale = font->ScaleX;
            inPass = true;
            draw();
            End();
            return;
        }
        const bjit::guest::Address material = *black::Draw2D::Material;
        const float scale = font->ScaleX;
        fontScale = scale;
        font->ScaleX *= narrow;
        inPass = true;
        Bind(0);
        const std::array<std::uint32_t, 2> priorAddressing = Address({ Clamp, Clamp });
        draw();
        FlushNative();
        inPass = false;
        font->ScaleX = scale;
        EndClips();
        Address(priorAddressing);
        Bind(material);
    }

    std::size_t GameCanvas::Convert(std::string_view text, std::array<char16_t, 512>& buffer)
    {
        std::size_t count = 0;
        while (!text.empty() && count + 2 < buffer.size())
        {
            const char32_t code = text::NextCodePoint(text);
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

    GPointer<black::Font> GameCanvas::Font(std::uint32_t address) const noexcept
    {
        if (address != 0)
        {
            return GPointer<black::Font>(address);
        }
        return inPass ? font : *black::Draw2D::TextFont;
    }

    float GameCanvas::OwnScale(GPointer<black::Font> gameFont) const noexcept
    {
        // Within a pass the pass's font is narrowed for drawing; its own scale is the one in
        // units.
        return inPass && gameFont == font ? fontScale : gameFont->ScaleX;
    }

    ui::scene::CapitalBand GameCanvas::Capitals(float size, ui::scene::TextFont from) const
    {
        if (from.Native)
        {
            const text::NativeFont::Capitals capitals = from.Native->GetCapitals(size);
            return { capitals.Top, capitals.Height };
        }
        constexpr std::uint16_t Capital = u'H';
        const GPointer<black::Font> gameFont = this->Font(from.Game);
        const GPointer<const black::FontGlyph> glyph = gameFont ? gameFont->Glyph(Capital) : nullptr;
        if (!glyph || glyph->Code != Capital)
        {
            return { 0.f, size };
        }
        const float scale = gameFont->ScaleY * size;
        return { glyph->Top * scale, glyph->Height * scale };
    }

    float GameCanvas::Measure(std::string_view text, float size, ui::scene::TextFont from)
    {
        if (from.Native)
        {
            return from.Native->Measure(text, size);
        }
        const GPointer<black::Font> gameFont = this->Font(from.Game);
        if (!gameFont)
        {
            return 0.f;
        }
        std::array<char16_t, 512> line;
        const std::size_t count = Convert(text, line);
        float advance = 0.f;
        for (std::size_t index = 0; index < count; ++index)
        {
            if (const GPointer<const black::FontGlyph> glyph = gameFont->Glyph(line[index]))
            {
                advance += glyph->Advance;
            }
        }
        return advance * OwnScale(gameFont) * size;
    }

    void GameCanvas::Text(std::string_view text, float x, float y, float size, Colour colour, bool shadow, ui::scene::TextFont from)
    {
        if (from.Native)
        {
            NativeText(text, x, y, size, colour, shadow, *from.Native);
            return;
        }
        const GPointer<black::Font> gameFont = this->Font(from.Game);
        if (!gameFont || !inPass)
            return;
        if (nativeImages)
        {
            std::array<char16_t, 512> line;
            const auto count = Convert(text, line);
            BitmapText(*gameFont, { line.data(), count }, x, y, size, colour, shadow);
            return;
        }
        if (Convert(text, scratch->Text) == 0)
        {
            return;
        }
        FlushNative();
        // The pass's font is narrowed already; another is narrowed while it draws.
        const float scale = gameFont->ScaleX;
        if (gameFont != font)
        {
            gameFont->ScaleX = scale * narrow;
        }
        const GPointer<const char16_t> characters(scratch.GetAddress() + offsetof(Scratch, Text));
        const GPointer<const Colour> tint(scratch.GetAddress() + offsetof(Scratch, Tint));
        for (int pass = shadow ? 1 : 0; pass >= 0; --pass)
        {
            const auto offset = static_cast<float>(pass);
            scratch->Tint = pass != 0 ? Colour{ 0.f, 0.f, 0.f, colour[3] } : colour;
            black::Draw2D::Text(gameFont, characters, (x + offset) * unit * narrow, (y + offset) * unit, size * unit, tint);
        }
        gameFont->ScaleX = scale;
    }

    void GameCanvas::Rectangle(float x, float y, float width, float height, Colour colour)
    {
        if (nativeImages)
        {
            SelectTexture(0);
            const float across = unit * narrow;
            AppendQuad({ x * across, y * unit, (x + width) * across, (y + height) * unit }, {}, PackedColour(colour));
            return;
        }
        FlushNative();
        scratch->Position = { x * unit * narrow, y * unit, width * unit * narrow, height * unit };
        scratch->Tint = colour;
        black::Draw2D::SolidRectangle(scratch.As<const float>());
    }

    std::optional<GameCanvas::AtlasImage> GameCanvas::GetAtlasImage(std::uint32_t image)
    {
        const GPointer<TextureHeader> texture = image != 0 && image <= PromptAtlas::Count ? atlas.Texture() : nullptr;
        if (!texture)
        {
            return std::nullopt;
        }
        const std::uint32_t index = image - 1;
        constexpr float Tile = 1.f / PromptAtlas::Grid;
        const float u = static_cast<float>(index % PromptAtlas::Grid) * Tile;
        const float v = static_cast<float>(index / PromptAtlas::Grid) * Tile;
        const SpriteRect& ink = atlas.Ink(index);
        return AtlasImage{ texture.GetAddress(), { u, v, u + Tile, v + Tile }, .5f - (.5f * (ink.Left + ink.Right) - u) / Tile, .5f - (.5f * (ink.Top + ink.Bottom) - v) / Tile };
    }

    void GameCanvas::Sprite(std::uint32_t image, float x, float y, float width, float height, float opacity)
    {
        const std::optional<AtlasImage> found = GetAtlasImage(image);
        if (!found)
        {
            return;
        }
        x += width * found->ShiftX;
        y += height * found->ShiftY;
        const float across = unit * narrow;
        if (nativeImages)
        {
            SelectTexture(found->Texture);
            AppendQuad({ x * across, y * unit, (x + width) * across, (y + height) * unit }, found->Cell, PackedColour({ 1.f, 1.f, 1.f, opacity }));
            return;
        }
        FlushNative();
        scratch->Position = { x * across, y * unit, (x + width) * across, (y + height) * unit };
        scratch->UV = { found->Cell.Left, found->Cell.Top, found->Cell.Right, found->Cell.Bottom };
        scratch->Tint = { 1.f, 1.f, 1.f, opacity };
        Bind(found->Texture);
        const bjit::guest::Address scratchAddress = scratch.GetAddress();
        black::Batch2D::TexturedRectangles(GPointer<const float>(scratchAddress + offsetof(Scratch, Position)), GPointer<const float>(scratchAddress + offsetof(Scratch, Tint)), GPointer<const std::array<float, 2>>(scratchAddress + offsetof(Scratch, Origin)), 1, GPointer<const float>(scratchAddress + offsetof(Scratch, UV)));
    }

    void GameCanvas::Line(float x, float y, float toX, float toY, Colour colour, float width)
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
            Rectangle(x - width * .5f, std::min(y, toY), width, length, colour);
            return;
        }
        const float nx = -dy * width * .5f / length;
        const float ny = dx * width * .5f / length;
        Triangle(x + nx, y + ny, x - nx, y - ny, toX + nx, toY + ny, colour);
        Triangle(x - nx, y - ny, toX - nx, toY - ny, toX + nx, toY + ny, colour);
    }

    void GameCanvas::TexturedTriangle(std::uint32_t texture, const std::array<float, 6>& corners, const std::array<float, 6>& uv, Colour colour)
    {
        const float across = unit * narrow;
        if (nativeImages)
        {
            SelectTexture(texture);
            const auto tint = PackedColour(colour);
            for (std::size_t i = 0; i < corners.size(); i += 2)
                figureBatch.push_back({ corners[i] * across, corners[i + 1] * unit, uv[i], uv[i + 1], tint });
            return;
        }
        FlushNative();
        scratch->Triangle = { corners[0] * across, corners[1] * unit, corners[2] * across, corners[3] * unit, corners[4] * across, corners[5] * unit };
        scratch->TriangleUV = uv;
        scratch->Tint = colour;
        Bind(texture);
        const bjit::guest::Address scratchAddress = scratch.GetAddress();
        black::Batch2D::TexturedStrip(GPointer<const float>(scratchAddress + offsetof(Scratch, Triangle)), GPointer<const float>(scratchAddress + offsetof(Scratch, Tint)), GPointer<const std::array<float, 2>>(scratchAddress + offsetof(Scratch, Origin)), 3, GPointer<const float>(scratchAddress + offsetof(Scratch, TriangleUV)));
    }

    void GameCanvas::Triangle(float x, float y, float bx, float by, float cx, float cy, Colour colour)
    {
        if (nativeImages)
        {
            TexturedTriangle(0, { x, y, bx, by, cx, cy }, {}, colour);
            return;
        }
        FlushNative();
        const float across = unit * narrow;
        scratch->Triangle = { x * across, y * unit, bx * across, by * unit, cx * across, cy * unit };
        scratch->TriangleUV = {};
        scratch->Tint = colour;
        Bind(0);
        const bjit::guest::Address scratchAddress = scratch.GetAddress();
        black::Batch2D::TexturedStrip(GPointer<const float>(scratchAddress + offsetof(Scratch, Triangle)), GPointer<const float>(scratchAddress + offsetof(Scratch, Tint)), GPointer<const std::array<float, 2>>(scratchAddress + offsetof(Scratch, Origin)), 3, GPointer<const float>(scratchAddress + offsetof(Scratch, TriangleUV)));
    }

    bool GameCanvas::PrepareWhite()
    {
        if (white)
            return true;
        auto* presentation = GetHost().Presentation;
        if (!presentation)
            return false;
        white = presentation->CreateNativeImage(1, 1);
        if (!white)
            return false;
        constexpr std::uint32_t Texel = 0xFFFFFFFF;
        presentation->UpdateNativeImage(white, std::as_bytes(std::span(&Texel, 1)), sizeof(Texel));
        return true;
    }

    void GameCanvas::SelectTexture(std::uint32_t texture)
    {
        if (!nativeBatch.empty() || batchTexture != texture)
            FlushNative();
        batchTexture = texture;
    }

    void GameCanvas::AppendQuad(SpriteRect box, SpriteRect uv, std::uint32_t tint)
    {
        using host::render::NativeVertex;
        const NativeVertex a = { box.Left, box.Top, uv.Left, uv.Top, tint };
        const NativeVertex b = { box.Right, box.Top, uv.Right, uv.Top, tint };
        const NativeVertex c = { box.Left, box.Bottom, uv.Left, uv.Bottom, tint };
        const NativeVertex d = { box.Right, box.Bottom, uv.Right, uv.Bottom, tint };
        figureBatch.insert(figureBatch.end(), { a, b, c, b, d, c });
    }

    void GameCanvas::BitmapText(const black::Font& face, std::u16string_view line, float x, float y, float size, Colour colour, bool shadow)
    {
        if (line.empty() || !face.Material || colour[3] <= 0.f)
            return;
        const auto first = face.Glyph(line.front());
        if (!first)
            return;
        SelectTexture(face.Material.GetAddress());
        const float across = unit * narrow;
        const float scaleX = face.ScaleX * size * across;
        const float scaleY = face.ScaleY * size * unit;
        // USA 0xD9695 cancels the first bearing. Glyph spacing scales the ink,
        // leaving the UV bounds and pen advance unchanged (0xD972F and 0xD98A1).
        for (int pass = shadow ? 1 : 0; pass >= 0; --pass)
        {
            const auto offset = static_cast<float>(pass);
            const auto tint = PackedColour(pass ? Colour{ 0.f, 0.f, 0.f, colour[3] } : colour);
            float pen = (x + offset) * across - first->Left * scaleX;
            const float origin = (y + offset) * unit;
            for (const char16_t code : line)
            {
                if (!code)
                    break;
                const auto glyph = face.Glyph(code);
                if (!glyph)
                    break;
                if (glyph->U >= 0.f)
                {
                    const float left = pen + glyph->Left * scaleX;
                    const float top = origin + glyph->Top * scaleY;
                    const float scale = glyph->Spaced ? face.Spacing : 1.f;
                    AppendQuad({ left, top, left + glyph->Width * scale * scaleX, top + glyph->Height * scale * scaleY }, { glyph->U, glyph->V, glyph->U + glyph->Width, glyph->V + glyph->Height }, tint);
                }
                pen += glyph->Advance * scaleX;
            }
        }
    }

    void GameCanvas::NativeImage(std::uint32_t image, const std::array<float, 6>& corners, Colour colour)
    {
        auto* const presentation = foundry::GetHost().Presentation;
        if (!inPass || !image || !presentation)
        {
            return;
        }
        const auto clip = GetNativeClip();
        if (clip.Left >= clip.Right || clip.Top >= clip.Bottom)
        {
            return;
        }
        FlushNative();
        if (!nativeImages && *black::Batch2D::VertexCount != 0)
        {
            black::Batch2D::Flush();
        }
        const float across = unit * narrow;
        const auto tint = PackedColour(colour);
        using host::render::NativeVertex;
        const NativeVertex a = { corners[0] * across, corners[1] * unit, 0.f, 0.f, tint };
        const NativeVertex b = { corners[2] * across, corners[3] * unit, 1.f, 0.f, tint };
        const NativeVertex c = { corners[4] * across, corners[5] * unit, 0.f, 1.f, tint };
        const NativeVertex d = { b.X + c.X - a.X, b.Y + c.Y - a.Y, 1.f, 1.f, tint };
        presentation->DrawNative(image, std::array{ a, b, c, b, d, c }, clip);
    }

    void GameCanvas::Fill(const ui::scene::Path& path, const ui::scene::Affine& transform, Colour colour)
    {
        if (!inPass || path.IsEmpty() || colour[3] <= 0.f)
        {
            return;
        }
        figureVertices.clear();
        foundry::host::Presentation* const presentation = foundry::GetHost().Presentation;
        const auto [width, height] = GetViewport();
        const auto [targetWidth, targetHeight] = presentation ? presentation->GetInterfaceSize() : std::array<std::uint32_t, 2>();
        if (width == 0 || height == 0)
        {
            return;
        }
        if (targetWidth == 0 || targetHeight == 0 || !PrepareWhite())
        {
            path.Tessellate(transform, figureVertices);
            for (std::size_t i = 0; i + 2 < figureVertices.size(); i += 3)
            {
                if (figureVertices[i].Coverage + figureVertices[i + 1].Coverage + figureVertices[i + 2].Coverage == 3.f)
                {
                    Triangle(figureVertices[i].Position.X, figureVertices[i].Position.Y, figureVertices[i + 1].Position.X, figureVertices[i + 1].Position.Y, figureVertices[i + 2].Position.X, figureVertices[i + 2].Position.Y, colour);
                }
            }
            return;
        }
        SelectTexture(0);
        if (!nativeImages && figureBatch.empty() && *black::Batch2D::VertexCount != 0)
        {
            // What the game has batched goes first.
            black::Batch2D::Flush();
        }
        // Tessellated in the interface's pixels, for the edges to fade over one of them.
        const float targetAcross = static_cast<float>(targetWidth) / static_cast<float>(width);
        const float targetDown = static_cast<float>(targetHeight) / static_cast<float>(height);
        path.Tessellate(ui::scene::Affine::Scaling({ unit * narrow * targetAcross, unit * targetDown }) * transform, figureVertices);
        for (const ui::scene::Path::Vertex& corner : figureVertices)
        {
            const std::uint32_t tint = PackedColour({ colour[0], colour[1], colour[2], colour[3] * corner.Coverage });
            figureBatch.push_back({ corner.Position.X / targetAcross, corner.Position.Y / targetDown, 0.5f, 0.5f, tint });
        }
    }

    void GameCanvas::NativeText(std::string_view text, float x, float y, float size, Colour colour, bool shadow, text::NativeFont& runtimeFont)
    {
        foundry::host::Presentation* const presentation = foundry::GetHost().Presentation;
        if (!inPass || !presentation || text.empty() || colour[3] <= 0.f)
        {
            return;
        }
        const auto [width, height] = GetViewport();
        const auto [targetWidth, targetHeight] = presentation->GetInterfaceSize();
        if (width == 0 || height == 0 || targetWidth == 0 || targetHeight == 0)
        {
            return;
        }
        // The interface's pixels a viewport's pixel, across and down, and a unit, down, which
        // the glyphs are rasterized at.
        const float targetAcross = static_cast<float>(targetWidth) / static_cast<float>(width);
        const float targetDown = static_cast<float>(targetHeight) / static_cast<float>(height);
        const float pixels = unit * targetDown;
        if (nativeFont != &runtimeFont || nativeGeneration != runtimeFont.GetGeneration())
        {
            FlushNative();
        }
        if (nativeBatch.empty())
        {
            // What the game has batched goes first.
            if (!nativeImages && *black::Batch2D::VertexCount != 0)
            {
                black::Batch2D::Flush();
            }
            nativeFont = &runtimeFont;
            nativeGeneration = runtimeFont.GetGeneration();
        }
        if (!figureBatch.empty())
        {
            FlushNative();
        }
        glyphs.clear();
        runtimeFont.Layout(text, size, pixels, glyphs);
        if (nativeGeneration != runtimeFont.GetGeneration())
        {
            // The image was emptied as the text was laid out: what was batched before is no
            // longer on it.
            nativeBatch.clear();
            nativeGeneration = runtimeFont.GetGeneration();
        }
        const float across = unit * narrow;
        for (int pass = shadow ? 1 : 0; pass >= 0; --pass)
        {
            const auto offset = static_cast<float>(pass);
            const Colour tint = pass != 0 ? Colour{ 0.f, 0.f, 0.f, colour[3] } : colour;
            const std::uint32_t packed = PackedColour(tint);
            // The line's top left on a whole pixel of the interface, its glyphs on whole
            // pixels from it.
            const float left = std::round((x + offset) * across * targetAcross) / targetAcross;
            const float top = std::round((y + offset) * unit * targetDown) / targetDown;
            for (const text::NativeGlyph& glyph : glyphs)
            {
                const host::render::NativeVertex topLeft = { left + glyph.Left * across, top + glyph.Top * unit, glyph.U0, glyph.V0, packed };
                const host::render::NativeVertex topRight = { left + glyph.Right * across, top + glyph.Top * unit, glyph.U1, glyph.V0, packed };
                const host::render::NativeVertex bottomLeft = { left + glyph.Left * across, top + glyph.Bottom * unit, glyph.U0, glyph.V1, packed };
                const host::render::NativeVertex bottomRight = { left + glyph.Right * across, top + glyph.Bottom * unit, glyph.U1, glyph.V1, packed };
                nativeBatch.insert(nativeBatch.end(), { topLeft, topRight, bottomLeft, topRight, bottomRight, bottomLeft });
            }
        }
    }

    host::render::NativeClip GameCanvas::GetNativeClip() const
    {
        const auto [width, height] = GetViewport();
        host::render::NativeClip clip = { 0.f, 0.f, static_cast<float>(width), static_cast<float>(height) };
        const float across = unit * narrow;
        for (const ClipBox& box : clips)
        {
            clip = { std::max(clip.Left, box.Left * across), std::max(clip.Top, box.Top * unit), std::min(clip.Right, box.Right * across), std::min(clip.Bottom, box.Bottom * unit) };
        }
        return clip;
    }

    void GameCanvas::FlushNative()
    {
        if (!figureBatch.empty())
        {
            const host::render::NativeClip clip = GetNativeClip();
            foundry::host::Presentation* const presentation = foundry::GetHost().Presentation;
            if (presentation && clip.Left < clip.Right && clip.Top < clip.Bottom)
            {
                if (nativeImages && batchTexture)
                {
                    GetHost().Direct3D->RecordFrame([&](auto& surface)
                    {
                        if (surface.BeginInterface().Width)
                        {
                            const auto image = nativeImages->BindCanvas(GPointer<const host::d3d::layout::Texture>(batchTexture));
                            surface.DrawTexture(image, figureBatch, clip);
                        }
                    });
                }
                else if (PrepareWhite())
                    presentation->DrawNative(white, figureBatch, clip);
            }
            figureBatch.clear();
        }
        if (nativeBatch.empty())
        {
            return;
        }
        foundry::host::Presentation* const presentation = foundry::GetHost().Presentation;
        const std::uint32_t image = presentation ? nativeFont->Image(*presentation) : 0;
        if (image != 0)
        {
            // The glyphs' places on the image as large as it is now.
            const float scale = 1.f / static_cast<float>(nativeFont->GetExtent());
            for (host::render::NativeVertex& vertex : nativeBatch)
            {
                vertex.U *= scale;
                vertex.V *= scale;
            }
            const host::render::NativeClip clip = GetNativeClip();
            if (clip.Left < clip.Right && clip.Top < clip.Bottom)
            {
                presentation->DrawNative(image, nativeBatch, clip);
            }
        }
        nativeBatch.clear();
    }
}
