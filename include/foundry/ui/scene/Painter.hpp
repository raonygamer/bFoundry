#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <string_view>

namespace foundry::interface
{
    class GameCanvas;
}

namespace foundry::ui::scene
{
    class DrawList;

    // Draws a scene, in canvas units, through a transform and an opacity. It records what is
    // drawn into the frame's draw list, which the stack hands to the backend that draws it,
    // the game canvas for now, once every scene has drawn; nothing reaches the game while a
    // scene draws. Shapes follow the whole transform; text is placed and scaled through it
    // but drawn upright, as the game's text does not rotate. Given to a scene's draw, on the
    // title's thread.
    class FOUNDRY_API Painter
    {
    public:
        // canvas measures text and gives the canvas's width.
        Painter(DrawList& list, interface::GameCanvas& canvas) noexcept;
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

        // How wide text, UTF-8, is at size, untransformed.
        float measure(std::string_view text, float size) const;
        // text, UTF-8, at size, its top at at.Y and its left, centre or right at at.X as align
        // says.
        void text(std::string_view text, Point at, float size, Colour colour, TextAlign align = TextAlign::Left, bool shadow = false);

    private:
        bool visible(Colour colour) const noexcept
        {
            return colour[3] * m_Tint[3] * m_Opacity > 0.f;
        }

        Colour shown(Colour colour) const noexcept
        {
            return faded(tinted(colour, m_Tint), m_Opacity);
        }

        DrawList& m_List;
        interface::GameCanvas& m_Canvas;
        Affine m_Transform;
        float m_Opacity = 1.f;
        Colour m_Tint = { 1.f, 1.f, 1.f, 1.f };
    };
}
