#include "GameCanvas.hpp"
#include "display/RetailDisplay.hpp"
#include <algorithm>
#include <blackout/GAllocator.hpp>
#include <blackout/GFunction.hpp>
#include <cmath>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace presentation
{
    namespace
    {
        using Pointer = blackout::GPointer<void>;
        using Register = blackout::GuestRegister;

        struct Drawing
        {
            static constexpr blackout::GFunction<void()> Begin{ 0xd99a0 }, End{ 0xd3740 }, Flush{ 0xd4c50 }, Apply{ 0x29ef0 };
            static constexpr blackout::GFunction<void(Pointer, Pointer, float, float, float, Pointer)> Text{ 0xd9600 };
            static constexpr blackout::GFunction<void(Pointer)> SolidRect{ 0xd71a0 };
            static constexpr blackout::GFunction<void(Pointer, unsigned, Pointer)> Quads{ 0xd6c00 }, Strip{ 0xd6850 };
            static constexpr blackout::GPointer<unsigned> Queued{ 0x2f3710 }, Material{ 0x56ef30 }, CachedMaterial{ 0x2f36ec };
            static constexpr blackout::GPointer<blackout::GPointer<retail::Font>> Small{ 0x2f433c };
        };

        struct Viewport
        {
            unsigned X, Y, Width, Height;
            static const blackout::GPointer<const Viewport> Current;
        };

        constexpr blackout::GPointer<const Viewport> Viewport::Current{ 0x279b50 + 0xee0 };
    }

    struct GameCanvas::Scratch
    {
        SpriteRect Position;
        std::array<float, 4> Colour;
        SpriteRect UV;
        std::array<float, 2> Origin;
        std::array<float, 6> Triangle, TriangleUV;
        wchar_t Text[512];
    };

    GameCanvas& GameCanvas::instance()
    {
        static GameCanvas s_Canvas;
        return s_Canvas;
    }

    std::array<unsigned, 2> GameCanvas::viewport()
    {
        return { Viewport::Current->Width, Viewport::Current->Height };
    }

    float GameCanvas::aspect()
    {
        return display::RetailDisplay::aspect();
    }

    bool GameCanvas::prepare()
    {
        const auto view = Viewport::Current;
        if (!view->Width || !view->Height)
            return false;
        if (!m_Scratch)
            m_Scratch = blackout::GAllocator::allocate<Scratch>();
        if (!m_Scratch)
            return false;
        m_Scratch->Origin = {};
        m_Unit = view->Height / 480.f;
        m_Narrow = float(view->Width) / view->Height / aspect();
        return true;
    }

    // The Flash player already owns a retail 2D pass. Submit its legends before
    // that pass ends so pause pages and frontend pages share draw order and fades.
    void GameCanvas::drawMovieSprites(std::span<const blackout::ViewSprite> sprites)
    {
        if (sprites.empty() || !prepare())
            return;
        const auto material = *Drawing::Material;
        const auto width = aspect() * 480.f;
        for (const auto& icon : sprites)
            sprite(icon.Image, icon.X * width, icon.Y * 480.f, icon.Width * width, icon.Height * 480.f, icon.Opacity);
        bind(material);
    }

    void GameCanvas::drawInMovie(void (*draw)(const blackout::HUDCanvas&))
    {
        m_Font = *Drawing::Small;
        if (!m_Font || !prepare())
            return;
        const auto material = *Drawing::Material;
        const float scale = m_Font->ScaleX;
        m_Font->ScaleX *= m_Narrow;
        bind(0);
        draw(canvas());
        m_Font->ScaleX = scale;
        if (*Drawing::Queued)
            Drawing::Flush();
        bind(material);
    }

    bool GameCanvas::begin()
    {
        m_Font = *Drawing::Small;
        if (!m_Font || !prepare())
            return false;
        Drawing::Begin();
        m_ScaleX = m_Font->ScaleX;
        m_Font->ScaleX *= m_Narrow;
        return true;
    }

    void GameCanvas::bind(unsigned material)
    {
        if (*Drawing::Material == material)
            return;
        if (*Drawing::Queued)
            Drawing::Flush();
        *Drawing::Material = material;
        *Drawing::CachedMaterial = material;
        Drawing::Apply();
    }

    void GameCanvas::end()
    {
        m_Font->ScaleX = m_ScaleX;
        if (*Drawing::Queued)
            Drawing::Flush();
        Drawing::End();
        *Drawing::Material = 0;
        Drawing::Apply();
    }

    void GameCanvas::release()
    {
        blackout::GAllocator::free(m_Scratch);
        m_Scratch = {};
    }

    unsigned GameCanvas::convert(const char* text)
    {
        if (!text || !*text)
            return 0;
        auto& buffer = m_Scratch->Text;
        const int count = MultiByteToWideChar(CP_UTF8, 0, text, -1, buffer, static_cast<int>(std::size(buffer)));
        return count > 0 ? count - 1 : 0;
    }

    float GameCanvas::measure(const char* text, float size)
    {
        const auto count = convert(text);
        float advance = 0;
        for (unsigned i = 0; i < count; ++i)
            if (auto glyph = m_Font->glyph(m_Scratch->Text[i]))
                advance += glyph->Advance;
        return advance * m_Font->ScaleX * size / m_Narrow;
    }

    void GameCanvas::text(const char* label, float x, float y, float size, std::array<float, 4> colour, bool shadow)
    {
        if (!convert(label))
            return;
        for (int i = int(shadow); i >= 0; --i)
        {
            m_Scratch->Colour = i ? std::array<float, 4>{ 0, 0, 0, colour[3] } : colour;
            Drawing::Text(m_Font, Pointer(m_Scratch.address() + static_cast<unsigned>(offsetof(Scratch, Text))), (x + i) * m_Unit * m_Narrow, (y + i) * m_Unit, size * m_Unit, Pointer(m_Scratch.address() + static_cast<unsigned>(offsetof(Scratch, Colour))));
        }
    }

    void GameCanvas::rectangle(float x, float y, float w, float h, std::array<float, 4> colour)
    {
        m_Scratch->Position = { x * m_Unit * m_Narrow, y * m_Unit, w * m_Unit * m_Narrow, h * m_Unit };
        m_Scratch->Colour = colour;
        Drawing::SolidRect(m_Scratch);
    }

    void GameCanvas::sprite(unsigned image, float x, float y, float width, float height, float opacity)
    {
        const auto& atlas = PromptAtlas::instance();
        if (!image || image > PromptAtlas::Count || !atlas.texture())
            return;
        const auto index = image - 1;
        constexpr float tile = 1.f / PromptAtlas::Grid;
        const float u = (index % PromptAtlas::Grid) * tile, v = (index / PromptAtlas::Grid) * tile;
        const auto& ink = atlas.ink(index);
        x += width * (.5f - (.5f * (ink.Left + ink.Right) - u) / tile);
        y += height * (.5f - (.5f * (ink.Top + ink.Bottom) - v) / tile);
        const float sx = m_Unit * m_Narrow;
        m_Scratch->Position = { x * sx, y * m_Unit, (x + width) * sx, (y + height) * m_Unit };
        m_Scratch->UV = { u, v, u + tile, v + tile };
        m_Scratch->Colour = { 1, 1, 1, opacity };
        bind(atlas.texture().address());
        Drawing::Quads.withRegisters({ { Register::EAX, m_Scratch.address() }, { Register::ECX, m_Scratch.address() + static_cast<unsigned>(offsetof(Scratch, Colour)) } }, Pointer(m_Scratch.address() + static_cast<unsigned>(offsetof(Scratch, Origin))), 1, Pointer(m_Scratch.address() + static_cast<unsigned>(offsetof(Scratch, UV))));
    }

    void GameCanvas::line(float x, float y, float bx, float by, std::array<float, 4> colour, float width)
    {
        const auto dx = bx - x, dy = by - y;
        const auto length = std::hypot(dx, dy);
        if (!(length > 0 && width > 0))
            return;
        if (dx == 0)
            return rectangle(x - width * .5f, std::min(y, by), width, length, colour);
        const auto nx = -dy * width * .5f / length, ny = dx * width * .5f / length;
        triangle(x + nx, y + ny, x - nx, y - ny, bx + nx, by + ny, colour);
        triangle(x - nx, y - ny, bx - nx, by - ny, bx + nx, by + ny, colour);
    }

    void GameCanvas::triangle(float x, float y, float bx, float by, float cx, float cy, std::array<float, 4> colour)
    {
        const float sx = m_Unit * m_Narrow;
        m_Scratch->Triangle = { x * sx, y * m_Unit, bx * sx, by * m_Unit, cx * sx, cy * m_Unit };
        m_Scratch->TriangleUV = {};
        m_Scratch->Colour = colour;
        bind(0);
        Drawing::Strip.withRegisters({ { Register::EAX, m_Scratch.address() + static_cast<unsigned>(offsetof(Scratch, Triangle)) }, { Register::ECX, m_Scratch.address() + static_cast<unsigned>(offsetof(Scratch, Colour)) } }, Pointer(m_Scratch.address() + static_cast<unsigned>(offsetof(Scratch, Origin))), 3, Pointer(m_Scratch.address() + static_cast<unsigned>(offsetof(Scratch, TriangleUV))));
    }

    blackout::HUDCanvas GameCanvas::canvas()
    {
        return { this, aspect() * 480.f, [](void* ctx, const char* text, float size)
        {
            return static_cast<GameCanvas*>(ctx)->measure(text, size);
        }, [](void* ctx, const char* text, float x, float y, float size, float tint, float alpha)
        {
            static_cast<GameCanvas*>(ctx)->text(text, x, y, size, { tint, tint, tint, alpha }, true);
        }, [](void* ctx, float x, float y, float w, float h, float tint, float alpha)
        {
            static_cast<GameCanvas*>(ctx)->rectangle(x, y, w, h, { tint, tint, tint, alpha });
        }, [](void* ctx, const char* text, float x, float y, float size, float tint, float alpha)
        {
            static_cast<GameCanvas*>(ctx)->text(text, x, y, size, { tint, tint, tint, alpha }, false);
        } };
    }
}
