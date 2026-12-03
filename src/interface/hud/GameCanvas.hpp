#pragma once
#include "core/game/GameFonts.hpp"
#include "interface/artwork/PromptAtlas.hpp"
#include <blackout/HUDLayer.hpp>
#include <span>
#include <string_view>

namespace presentation
{
    class GameCanvas
    {
    public:
        static GameCanvas& instance();
        static std::array<unsigned, 2> viewport();
        static float aspect();
        bool begin();
        void drawMovieSprites(std::span<const blackout::ViewSprite> sprites);
        // shapes only, within the movie's pass
        void drawInMovie(void (*draw)(const blackout::HUDCanvas&));
        void end();
        void release();
        blackout::HUDCanvas canvas();
        void sprite(unsigned image, float x, float y, float width, float height, float opacity);
        float measure(const char* text, float size);
        void text(const char* text, float x, float y, float size, std::array<float, 4> colour, bool shadow);
        void rectangle(float x, float y, float w, float h, std::array<float, 4> colour);
        void line(float x, float y, float bx, float by, std::array<float, 4> colour, float width);
        void triangle(float x, float y, float bx, float by, float cx, float cy, std::array<float, 4> colour);
        static void bind(std::uint32_t material);

    private:
        struct Scratch;
        blackout::GPointer<Scratch> m_Scratch;
        blackout::GPointer<retail::Font> m_Font;
        float m_Unit{}, m_Narrow{}, m_ScaleX{};
        bool prepare();
        unsigned convert(const char* text);
    };
}
