#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <cstdint>
#include <string_view>

namespace foundry::interface
{
    class GameCanvas;
}

namespace foundry::ui::scene
{
    class ButtonGlyphs;
    class DrawList;

    // Draws a scene, in canvas units, through a transform, a colour transform and an opacity. It records what is
    // drawn into the frame's draw list, which the stack hands to the backend that draws it,
    // the game canvas for now, once every scene has drawn; nothing reaches the game while a
    // scene draws. Shapes follow the whole transform; text is placed and scaled through it
    // but drawn upright, as the game's text does not rotate. Given to a scene's draw, on the
    // title's thread.
    class FOUNDRY_API Painter
    {
    public:
        // canvas measures text and gives the canvas's width.
        // glyphs draws ButtonGlyph; none draws none.
        Painter(DrawList& list, interface::GameCanvas& canvas, const ButtonGlyphs* glyphs = nullptr) noexcept;
        Painter(const Painter&) = delete;
        Painter& operator=(const Painter&) = delete;

        // The canvas's width and height, which are 480.
        float width() const noexcept;

        float height() const noexcept
        {
            return 480.f;
        }

        const Affine& transform() const noexcept
        {
            return m_Transform;
        }

        void setTransform(const Affine& transform) noexcept
        {
            m_Transform = transform;
        }

        float opacity() const noexcept
        {
            return m_Opacity;
        }

        void setOpacity(float opacity) noexcept
        {
            m_Opacity = opacity;
        }

        // Transforms every colour drawn, after the tint.
        const ColourTransform& colourTransform() const noexcept
        {
            return m_ColourTransform;
        }

        void setColourTransform(const ColourTransform& transform) noexcept
        {
            m_ColourTransform = transform;
        }

        // Multiplies every colour drawn.
        Colour tint() const noexcept
        {
            return m_Tint;
        }

        void setTint(Colour tint) noexcept
        {
            m_Tint = tint;
        }

        void rectangle(const Rect& rect, Colour colour);
        // The rectangle's border, thickness inside it.
        void outline(const Rect& rect, Colour colour, float thickness);
        void line(Point from, Point to, Colour colour, float thickness);
        void triangle(Point a, Point b, Point c, Colour colour);
        // A triangle of a texture, the title-memory address of its Direct3D header: its
        // corners, and their places on the texture, from 0 to 1 across and down it.
        void texturedTriangle(std::uint32_t texture, const std::array<Point, 3>& corners, const std::array<Point, 3>& uv, Colour colour);

        // The prompts' artwork's image (PromptAtlas), 1 plus its index, its ink centred in
        // box, its white tinted by colour.
        void image(std::uint32_t image, const Rect& box, Colour colour);
        // button's glyph, or key's while the keyboard is used (ButtonGlyphs), as image.
        void glyph(std::int32_t button, std::string_view key, const Rect& box, Colour colour);

        // Cuts what is drawn after it to box, through the transform, within the clips before
        // it, until popClip: to the box around it where the transform rotates it.
        void pushClip(const Rect& box);
        void popClip();

        // How wide text, UTF-8, is at size in font, untransformed.
        float measure(std::string_view text, float size, TextFont font = {}) const;
        // Where font's capitals stand on a line at size, untransformed.
        CapitalBand capitals(float size, TextFont font = {}) const;
        // text, UTF-8, at size in font, its top at at.Y and its left, centre or right at at.X
        // as align says.
        void text(std::string_view text, Point at, float size, Colour colour, TextAlign align = TextAlign::Left, bool shadow = false, TextFont font = {});

    private:
        bool visible(Colour colour) const noexcept
        {
            return colour[3] * m_Tint[3] * m_Opacity > 0.f;
        }

        Colour shown(Colour colour) const noexcept;

        DrawList& m_List;
        interface::GameCanvas& m_Canvas;
        const ButtonGlyphs* m_Glyphs;
        Affine m_Transform;
        float m_Opacity = 1.f;
        Colour m_Tint = { 1.f, 1.f, 1.f, 1.f };
        ColourTransform m_ColourTransform;
    };
}
