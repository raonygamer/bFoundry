#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <array>
#include <cstdint>
#include <string_view>

namespace foundry::interface
{
    class GameCanvas;

    namespace layout
    {
        struct GammaRamp;
    }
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

        // Shows the red, green and blue of every colour drawn through ramp, or as they are
        // where null: as the stack shows a scene through the game's gamma ramp, which its
        // fade and brightness build (Scene::fadesWithGame). Beneath the tint, which the
        // widgets set. A texture's texels are scaled as white is, not curved.
        void setRamp(const interface::layout::GammaRamp* ramp) noexcept
        {
            m_Ramp = ramp;
        }

        void rectangle(const Rect& rect, Colour colour);
        // The rectangle's border, thickness inside it.
        void outline(const Rect& rect, Colour colour, float thickness);
        void line(Point from, Point to, Colour colour, float thickness);
        void triangle(Point a, Point b, Point c, Colour colour);
        // A triangle of a texture, the title-memory address of its Direct3D header: its
        // corners, and their places on the texture, from 0 to 1 across and down it.
        void texturedTriangle(std::uint32_t texture, const std::array<Point, 3>& corners, const std::array<Point, 3>& uv, Colour colour);

        // How wide text, UTF-8, is at size in font, untransformed.
        float measure(std::string_view text, float size, GameFont font = 0) const;
        // text, UTF-8, at size in font, its top at at.Y and its left, centre or right at at.X
        // as align says.
        void text(std::string_view text, Point at, float size, Colour colour, TextAlign align = TextAlign::Left, bool shadow = false, GameFont font = 0);

    private:
        bool visible(Colour colour) const noexcept
        {
            return colour[3] * m_Tint[3] * m_Opacity > 0.f;
        }

        Colour shown(Colour colour) const noexcept;

        DrawList& m_List;
        interface::GameCanvas& m_Canvas;
        Affine m_Transform;
        float m_Opacity = 1.f;
        Colour m_Tint = { 1.f, 1.f, 1.f, 1.f };
        const interface::layout::GammaRamp* m_Ramp = nullptr;
    };
}
