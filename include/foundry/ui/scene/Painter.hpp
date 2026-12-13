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
        // gameCanvas measures text and gives the canvas's width.
        // glyphDrawer draws ButtonGlyph; none draws none.
        Painter(DrawList& drawList, interface::GameCanvas& gameCanvas, const ButtonGlyphs* glyphDrawer = nullptr) noexcept;
        Painter(const Painter&) = delete;
        Painter& operator=(const Painter&) = delete;

        // The canvas's width and height, which are 480.
        float GetWidth() const noexcept;

        float GetHeight() const noexcept
        {
            return 480.f;
        }

        const Affine& GetTransform() const noexcept
        {
            return transform;
        }

        void SetTransform(const Affine& matrix) noexcept
        {
            transform = matrix;
        }

        float GetOpacity() const noexcept
        {
            return opacity;
        }

        void SetOpacity(float level) noexcept
        {
            opacity = level;
        }

        // Transforms every colour drawn, after the tint.
        const ColourTransform& GetColourTransform() const noexcept
        {
            return colourTransform;
        }

        void SetColourTransform(const ColourTransform& adjustment) noexcept
        {
            colourTransform = adjustment;
        }

        // Multiplies every colour drawn.
        Colour GetTint() const noexcept
        {
            return tint;
        }

        void SetTint(Colour colour) noexcept
        {
            tint = colour;
        }

        void Rectangle(const Rect& rect, Colour colour);
        // The rectangle's border, thickness inside it.
        void Outline(const Rect& rect, Colour colour, float thickness);
        void Line(Point from, Point to, Colour colour, float thickness);
        void Triangle(Point a, Point b, Point c, Colour colour);
        // A triangle of a texture, the title-memory address of its Direct3D header: its
        // corners, and their places on the texture, from 0 to 1 across and down it.
        void TexturedTriangle(std::uint32_t texture, const std::array<Point, 3>& corners, const std::array<Point, 3>& uv, Colour colour);

        // The prompts' artwork's image (PromptAtlas), 1 plus its index, its ink centred in
        // box, its white tinted by colour.
        void Image(std::uint32_t image, const Rect& box, Colour colour);
        // button's glyph, or key's while the keyboard is used (ButtonGlyphs), as image.
        void Glyph(std::int32_t button, std::string_view key, const Rect& box, Colour colour);

        // Cuts what is drawn after it to box, through the transform, within the clips before
        // it, until PopClip: to the box around it where the transform rotates it.
        void PushClip(const Rect& box);
        void PopClip();

        // How wide text, UTF-8, is at size in font, untransformed.
        float Measure(std::string_view text, float size, TextFont font = {}) const;
        // Where font's capitals stand on a line at size, untransformed.
        CapitalBand Capitals(float size, TextFont font = {}) const;
        // text, UTF-8, at size in font, its top at at.Y and its left, centre or right at at.X
        // as align says.
        void Text(std::string_view text, Point at, float size, Colour colour, TextAlign align = TextAlign::Left, bool shadow = false, TextFont font = {});

    private:
        bool IsVisible(Colour colour) const noexcept
        {
            return colour[3] * tint[3] * opacity > 0.f;
        }

        Colour Shown(Colour colour) const noexcept;

        DrawList& list;
        interface::GameCanvas& canvas;
        const ButtonGlyphs* glyphs;
        Affine transform;
        float opacity = 1.f;
        Colour tint = { 1.f, 1.f, 1.f, 1.f };
        ColourTransform colourTransform;
    };
}
