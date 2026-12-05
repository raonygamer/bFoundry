#pragma once

#include <blackout/Export.hpp>

#include <blackout/interface/artwork/PromptAtlas.hpp>
#include <blackout/ui/MenuFont.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/GPointer.hpp>
#include <blackout/GSymbol.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <string_view>

namespace blackout::interface
{
    // Draws through the game's own 2D drawing, as its HUD and menus are drawn: text in the
    // game's font, rectangles, triangles, lines and the prompts' artwork. Its space is the
    // game's 480 lines high and as wide as the display shows them, aspect() * 480; what it
    // draws keeps its shape on a widescreen TV. Either in a pass of its own, from begin to
    // end, or within the front end's movies' pass. On the title's thread, as the game draws.
    class HUDPlacement;

    class BLACKOUT_API GameCanvas
    {
    public:
        using Colour = std::array<float, 4>;

        // hud places the game's HUD, which leaves the canvas's own passes as they are.
        GameCanvas(const GSymbolTable& symbols, PromptAtlas& atlas, HUDPlacement& hud);
        GameCanvas(const GameCanvas&) = delete;
        GameCanvas& operator=(const GameCanvas&) = delete;

        // Whether the game's drawing is as the canvas expects.
        bool available() const noexcept
        {
            return m_Available;
        }

        // The viewport's width and height, in pixels.
        static std::array<std::uint32_t, 2> viewport() noexcept;
        // The display's shape: 16:9 on a widescreen TV, 4:3 otherwise.
        static float aspect() noexcept;

        float width() const noexcept
        {
            return aspect() * 480.f;
        }

        // A pass of its own, which end ends: false where there is nothing to draw on.
        bool begin();
        void end();

        // Runs draw within the front end's movies' pass, which it leaves as it was.
        void drawInMovie(const std::function<void()>& draw);

        // How wide text, UTF-8, is at size.
        float measure(std::string_view text, float size);
        void text(std::string_view text, float x, float y, float size, Colour colour, bool shadow);
        void rectangle(float x, float y, float width, float height, Colour colour);
        // The atlas's image, 1 plus its index, its ink centred in the box.
        void sprite(std::uint32_t image, float x, float y, float width, float height, float opacity);
        void line(float x, float y, float toX, float toY, Colour colour, float width);
        void triangle(float x, float y, float bx, float by, float cx, float cy, Colour colour);

    private:
        struct Scratch
        {
            SpriteRect Position;
            Colour Tint;
            SpriteRect UV;
            std::array<float, 2> Origin;
            std::array<float, 6> Triangle;
            std::array<float, 6> TriangleUV;
            std::array<char16_t, 512> Text;
        };

        bool prepare();
        void bind(bjit::Address material);
        // Writes text into the scratch's, as UTF-16: how many characters.
        std::size_t convert(std::string_view text);

        PromptAtlas& m_Atlas;
        HUDPlacement& m_HUD;
        bool m_Available = false;
        GFunction<void()> m_Begin;
        GFunction<void()> m_End;
        GFunction<void(GPointer<const ui::Font>, GPointer<const char16_t>, float, float, float, GPointer<const Colour>)> m_Text;
        // Batch2D's: (offset, count, uv), the points in EAX and the colour in ECX.
        GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)> m_Rectangles;
        GFunction<void(GPointer<const std::array<float, 2>>, std::uint32_t, GPointer<const float>)> m_Strip;
        GPointer<Scratch> m_Scratch;
        GPointer<ui::Font> m_Font;
        // Pixels a unit, and how much narrower than square a unit across is drawn.
        float m_Unit = 1.f;
        float m_Narrow = 1.f;
        float m_FontScale = 1.f;
    };
}
