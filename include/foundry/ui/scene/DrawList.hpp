#pragma once

#include <foundry/Export.hpp>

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
    class FOUNDRY_API DrawList
    {
    public:
        struct Command
        {
            enum class Kind : std::uint8_t
            {
                Rectangle,
                Triangle,
                Line,
                Text,
                TexturedTriangle,
                // Cuts what follows to a rectangle, within the clips before it, until its
                // ClipEnd.
                Clip,
                ClipEnd
            };

            Kind Type = Kind::Rectangle;
            bool Shadow = false;
            TextFont Font = {};
            Colour Tint = {};
            // A rectangle's left, top, width and height; a triangle's three corners; a
            // line's ends and width; text's left, top and size.
            std::array<float, 6> Values = {};
            // A textured triangle's corners' places on its texture, and the texture: the
            // title-memory address of its Direct3D header.
            std::array<float, 6> UV = {};
            std::uint32_t Texture = 0;
            // Text, in the list's characters.
            std::uint32_t TextStart = 0;
            std::uint32_t TextLength = 0;
        };

        void Clear() noexcept
        {
            commands.clear();
            characters.clear();
        }

        bool IsEmpty() const noexcept
        {
            return commands.empty();
        }

        void Rectangle(float x, float y, float width, float height, Colour colour)
        {
            commands.push_back({ .Type = Command::Kind::Rectangle, .Tint = colour, .Values = { x, y, width, height } });
        }

        void Triangle(Point a, Point b, Point c, Colour colour)
        {
            commands.push_back({ .Type = Command::Kind::Triangle, .Tint = colour, .Values = { a.X, a.Y, b.X, b.Y, c.X, c.Y } });
        }

        void Line(Point from, Point to, Colour colour, float width)
        {
            commands.push_back({ .Type = Command::Kind::Line, .Tint = colour, .Values = { from.X, from.Y, to.X, to.Y, width } });
        }

        void Text(std::string_view text, Point at, float size, Colour colour, bool shadow, TextFont font)
        {
            const auto start = static_cast<std::uint32_t>(characters.size());
            characters.append(text);
            commands.push_back({ .Type = Command::Kind::Text, .Shadow = shadow, .Font = font, .Tint = colour, .Values = { at.X, at.Y, size }, .TextStart = start, .TextLength = static_cast<std::uint32_t>(text.size()) });
        }

        void TexturedTriangle(std::uint32_t texture, const std::array<Point, 3>& corners, const std::array<Point, 3>& uv, Colour colour)
        {
            commands.push_back({ .Type = Command::Kind::TexturedTriangle, .Tint = colour, .Values = { corners[0].X, corners[0].Y, corners[1].X, corners[1].Y, corners[2].X, corners[2].Y }, .UV = { uv[0].X, uv[0].Y, uv[1].X, uv[1].Y, uv[2].X, uv[2].Y }, .Texture = texture });
        }

        void Clip(const Rect& box)
        {
            commands.push_back({ .Type = Command::Kind::Clip, .Values = { box.X, box.Y, box.Width, box.Height } });
        }

        void EndClip()
        {
            commands.push_back({ .Type = Command::Kind::ClipEnd });
        }

        // other's commands after its own.
        void Append(const DrawList& other)
        {
            const auto offset = static_cast<std::uint32_t>(characters.size());
            characters.append(other.characters);
            const std::size_t first = commands.size();
            commands.insert(commands.end(), other.commands.begin(), other.commands.end());
            for (std::size_t index = first; index < commands.size(); index++)
            {
                commands[index].TextStart += offset;
            }
        }

        // Draws the list through the game's 2D drawing, and its text in the runtime's fonts
        // natively, within the canvas's pass.
        void Replay(interface::GameCanvas& canvas) const;

    private:
        std::vector<Command> commands;
        std::string characters;
    };
}
