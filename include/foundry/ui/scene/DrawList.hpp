#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/scene/Path.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace foundry::interface
{
    class GameCanvas;
}

namespace foundry::ui::scene
{
    class DirectCanvas;

    /// Stores transformed commands in canvas units for later replay.
    ///
    /// Scene painters reuse the host buffers across frames so the drawing backend can change independently.
    class FOUNDRY_API DrawList
    {
    public:
        /// One primitive or clip operation ready for canvas replay.
        struct Command
        {
            /// Selects the payload and drawing operation.
            enum class Kind : std::uint8_t
            {
                /// Filled axis-aligned box.
                Rectangle,
                /// Three solid vertices.
                Triangle,
                /// Stroke between two endpoints.
                Line,
                /// Line stored in the shared character buffer.
                Text,
                /// Three positions and matching texture coordinates.
                TexturedTriangle,
                /// Cuts what follows to a rectangle, within the clips before it, until its ClipEnd.
                Clip,
                ClipEnd,     ///< Return to the enclosing clip.
                NativeImage, ///< Presentation-owned image occupying a transformed rectangle.
                Path         ///< Figure with smooth edges, its transform to canvas units in Values.
            };

            Kind Type = Kind::Rectangle; ///< Operation to issue at this position in the list.
            bool Shadow = false;         ///< Whether the text has a drop shadow.
            TextFont Font = {};          ///< Font selection retaining a borrowed native face if present.
            Colour Tint = {};            ///< Final RGBA for a shape, line, image or text.
            /// Packed canvas geometry for a box (left, top, width, height), three vertices, a segment with its
            /// width, a line of text (left, top, size) or a path's transform in Affine's order.
            std::array<float, 6> Values = {};
            /// Three pairs of texture coordinates matching the triangle corners.
            std::array<float, 6> UV = {};
            std::uint32_t Texture = 0; ///< Title texture address, native image handle or index of a path, according to Type.
            /// Byte offset of a line in the shared character buffer.
            std::uint32_t TextStart = 0;
            std::uint32_t TextLength = 0; ///< Number of UTF-8 bytes in the line.
        };

        /// Discards all commands and copied text, retaining capacity for reuse.
        void Clear() noexcept
        {
            commands.clear();
            characters.clear();
            paths.clear();
        }

        /// Checks for work awaiting replay.
        ///
        /// @return True if there are no commands.
        bool IsEmpty() const noexcept
        {
            return commands.empty();
        }

        /// Records an axis-aligned filled box in canvas units.
        ///
        /// @param x Left edge.
        /// @param y Top edge.
        /// @param width Horizontal extent in canvas units.
        /// @param height Vertical extent in canvas units.
        /// @param colour Final RGBA after all painter adjustments.
        void Rectangle(float x, float y, float width, float height, Colour colour)
        {
            commands.push_back({ .Type = Command::Kind::Rectangle, .Tint = colour, .Values = { x, y, width, height } });
        }

        /// Records a solid triangle in canvas coordinates.
        ///
        /// @param a First vertex.
        /// @param b Second vertex.
        /// @param c Third vertex.
        /// @param colour Final RGBA after all painter adjustments.
        void Triangle(Point a, Point b, Point c, Colour colour)
        {
            commands.push_back({ .Type = Command::Kind::Triangle, .Tint = colour, .Values = { a.X, a.Y, b.X, b.Y, c.X, c.Y } });
        }

        /// @param image Live native image handle, retained by the caller through replay.
        /// @param corners Top left, top right and bottom left in canvas space.
        /// @param colour Final modulation after painter adjustments.
        void NativeImage(std::uint32_t image, const std::array<Point, 3>& corners, Colour colour)
        {
            commands.push_back({ .Type = Command::Kind::NativeImage, .Tint = colour, .Values = { corners[0].X, corners[0].Y, corners[1].X, corners[1].Y, corners[2].X, corners[2].Y }, .Texture = image });
        }

        /// Records a segment with a canvas-space stroke width.
        ///
        /// @param from First endpoint.
        /// @param to Second endpoint.
        /// @param colour Final RGBA after all painter adjustments.
        /// @param width Stroke thickness in canvas units.
        void Line(Point from, Point to, Colour colour, float width)
        {
            commands.push_back({ .Type = Command::Kind::Line, .Tint = colour, .Values = { from.X, from.Y, to.X, to.Y, width } });
        }

        /// Copies a line into the character buffer and records its placement.
        ///
        /// @param text UTF-8 line.
        /// @param at Top-left origin.
        /// @param size Font size in drawing units.
        /// @param colour Final RGBA after all painter adjustments.
        /// @param shadow Whether to draw a shadow.
        /// @param font Font to use, borrowing any native face through replay.
        void Text(std::string_view text, Point at, float size, Colour colour, bool shadow, TextFont font)
        {
            const auto start = static_cast<std::uint32_t>(characters.size());
            characters.append(text);
            commands.push_back({ .Type = Command::Kind::Text, .Shadow = shadow, .Font = font, .Tint = colour, .Values = { at.X, at.Y, size }, .TextStart = start, .TextLength = static_cast<std::uint32_t>(text.size()) });
        }

        /// Records a textured triangle without copying the texture.
        ///
        /// @param texture Title address of a Direct3D texture header valid through replay.
        /// @param corners Three positions in drawing order.
        /// @param uv Corresponding texture coordinates from zero to one across and down.
        /// @param colour Final RGBA after all painter adjustments.
        void TexturedTriangle(std::uint32_t texture, const std::array<Point, 3>& corners, const std::array<Point, 3>& uv, Colour colour)
        {
            commands.push_back({ .Type = Command::Kind::TexturedTriangle, .Tint = colour, .Values = { corners[0].X, corners[0].Y, corners[1].X, corners[1].Y, corners[2].X, corners[2].Y }, .UV = { uv[0].X, uv[0].Y, uv[1].X, uv[1].Y, uv[2].X, uv[2].Y }, .Texture = texture });
        }

        /// Records a figure whose edges are smoothed at the display's resolution.
        ///
        /// @param path Figure kept until the list is cleared.
        /// @param transform From the figure's units to canvas units.
        /// @param colour Final RGBA.
        void Fill(std::shared_ptr<const scene::Path> path, const Affine& transform, Colour colour)
        {
            commands.push_back({ .Type = Command::Kind::Path, .Tint = colour, .Values = { transform.A, transform.B, transform.C, transform.D, transform.X, transform.Y }, .Texture = static_cast<std::uint32_t>(paths.size()) });
            paths.push_back(std::move(path));
        }

        /// Restricts subsequent commands to the intersection with the current clip.
        ///
        /// @param box Canvas rectangle active until EndClip.
        void Clip(const Rect& box)
        {
            commands.push_back({ .Type = Command::Kind::Clip, .Values = { box.X, box.Y, box.Width, box.Height } });
        }

        /// Restores the clip preceding the latest unmatched Clip.
        void EndClip()
        {
            commands.push_back({ .Type = Command::Kind::ClipEnd });
        }

        /// Copies another list after the current commands and adjusts its text offsets.
        ///
        /// @param other Distinct list whose commands and characters to copy.
        void Append(const DrawList& other)
        {
            const auto offset = static_cast<std::uint32_t>(characters.size());
            const auto firstPath = static_cast<std::uint32_t>(paths.size());
            characters.append(other.characters);
            paths.insert(paths.end(), other.paths.begin(), other.paths.end());
            const std::size_t first = commands.size();
            commands.insert(commands.end(), other.commands.begin(), other.commands.end());
            for (std::size_t index = first; index < commands.size(); index++)
            {
                commands[index].TextStart += offset;
                if (commands[index].Type == Command::Kind::Path)
                {
                    commands[index].Texture += firstPath;
                }
            }
        }

        /// Issues the recorded commands within an active canvas pass, drawing native fonts through the runtime.
        ///
        /// @param canvas Canvas receiving commands in recording order.
        void Replay(interface::GameCanvas& canvas) const;

        /// Builds host-owned geometry for independent presentation without touching guest memory.
        ///
        /// @param canvas Direct destination using the same font as the recording painter.
        /// @return False for title-only content or an invalidated glyph atlas.
        bool Replay(DirectCanvas& canvas) const;

    private:
        std::vector<Command> commands; ///< Ordered replay stream reused across frames.
        std::string characters;        ///< UTF-8 bytes shared by text commands through offsets.
        /// Figures shared with the components that recorded them.
        std::vector<std::shared_ptr<const Path>> paths;
    };
}
