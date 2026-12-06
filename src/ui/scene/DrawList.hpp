#pragma once

#include <foundry/ui/scene/Geometry.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::interface
{
    class GameCanvas;
}

namespace foundry::ui::scene
{
    // A frame's drawing, as the scenes' painters record it, in canvas units and already
    // transformed: kept in host memory and reused from frame to frame, then replayed by a
    // backend, so that what draws it can change without the scenes changing.
    class DrawList
    {
    public:
        struct Command
        {
            enum class Kind : std::uint8_t
            {
                Rectangle,
                Triangle,
                Line,
                Text
            };

            Kind Type = Kind::Rectangle;
            bool Shadow = false;
            Colour Tint = {};
            // A rectangle's left, top, width and height; a triangle's three corners; a
            // line's ends and width; text's left, top and size.
            std::array<float, 6> Values = {};
            // Text, in the list's characters.
            std::uint32_t TextStart = 0;
            std::uint32_t TextLength = 0;
        };

        void clear() noexcept
        {
            m_Commands.clear();
            m_Characters.clear();
        }

        bool empty() const noexcept
        {
            return m_Commands.empty();
        }

        void rectangle(float x, float y, float width, float height, Colour colour)
        {
            m_Commands.push_back({ .Type = Command::Kind::Rectangle, .Tint = colour, .Values = { x, y, width, height } });
        }

        void triangle(Point a, Point b, Point c, Colour colour)
        {
            m_Commands.push_back({ .Type = Command::Kind::Triangle, .Tint = colour, .Values = { a.X, a.Y, b.X, b.Y, c.X, c.Y } });
        }

        void line(Point from, Point to, Colour colour, float width)
        {
            m_Commands.push_back({ .Type = Command::Kind::Line, .Tint = colour, .Values = { from.X, from.Y, to.X, to.Y, width } });
        }

        void text(std::string_view text, Point at, float size, Colour colour, bool shadow)
        {
            const auto start = static_cast<std::uint32_t>(m_Characters.size());
            m_Characters.append(text);
            m_Commands.push_back({ .Type = Command::Kind::Text, .Shadow = shadow, .Tint = colour, .Values = { at.X, at.Y, size }, .TextStart = start, .TextLength = static_cast<std::uint32_t>(text.size()) });
        }

        // Draws the list through the game's 2D drawing, within the canvas's pass.
        void replay(interface::GameCanvas& canvas) const;

    private:
        std::vector<Command> m_Commands;
        std::string m_Characters;
    };
}
