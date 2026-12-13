#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// The plane scenes draw on: the game canvas's units, 480 high and as wide as the display
// shows them, from the top left, y down.
namespace foundry::text
{
    class NativeFont;
}

namespace foundry::ui::scene
{
    struct Point
    {
        float X = 0.f;
        float Y = 0.f;

        constexpr Point operator+(Point other) const noexcept
        {
            return { X + other.X, Y + other.Y };
        }

        constexpr Point operator-(Point other) const noexcept
        {
            return { X - other.X, Y - other.Y };
        }

        constexpr Point operator*(float factor) const noexcept
        {
            return { X * factor, Y * factor };
        }

        // Each axis by the other's.
        constexpr Point Scaled(Point factor) const noexcept
        {
            return { X * factor.X, Y * factor.Y };
        }

        constexpr bool operator==(const Point&) const noexcept = default;
    };

    struct Rect
    {
        float X = 0.f;
        float Y = 0.f;
        float Width = 0.f;
        float Height = 0.f;

        constexpr Point GetOrigin() const noexcept
        {
            return { X, Y };
        }

        constexpr Point GetSize() const noexcept
        {
            return { Width, Height };
        }

        constexpr Point GetCentre() const noexcept
        {
            return { X + Width * 0.5f, Y + Height * 0.5f };
        }

        constexpr bool Contains(Point point) const noexcept
        {
            return point.X >= X && point.Y >= Y && point.X < X + Width && point.Y < Y + Height;
        }

        constexpr bool operator==(const Rect&) const noexcept = default;
    };

    // A 2D affine transform, as the matrix [A C X; B D Y; 0 0 1] applied to a column point.
    struct Affine
    {
        float A = 1.f;
        float B = 0.f;
        float C = 0.f;
        float D = 1.f;
        float X = 0.f;
        float Y = 0.f;

        static constexpr Affine Translation(Point offset) noexcept
        {
            return { 1.f, 0.f, 0.f, 1.f, offset.X, offset.Y };
        }

        static constexpr Affine Scaling(Point factor) noexcept
        {
            return { factor.X, 0.f, 0.f, factor.Y, 0.f, 0.f };
        }

        static Affine Rotation(float radians) noexcept
        {
            const float cosine = std::cos(radians);
            const float sine = std::sin(radians);
            return { cosine, sine, -sine, cosine, 0.f, 0.f };
        }

        // This after other: other's transform first, then this one's.
        constexpr Affine operator*(const Affine& other) const noexcept
        {
            return { A * other.A + C * other.B, B * other.A + D * other.B, A * other.C + C * other.D, B * other.C + D * other.D, A * other.X + C * other.Y + X, B * other.X + D * other.Y + Y };
        }

        constexpr Point Apply(Point point) const noexcept
        {
            return { A * point.X + C * point.Y + X, B * point.X + D * point.Y + Y };
        }

        // Whether it keeps axis-aligned rectangles axis-aligned, with no rotation or shear.
        constexpr bool IsAxisAligned() const noexcept
        {
            return B == 0.f && C == 0.f;
        }

        // How much it scales lengths, as the square root of its area's scale.
        float GetUniformScale() const noexcept
        {
            return std::sqrt(std::fabs(A * D - B * C));
        }

        // Its inverse, or none where it collapses the plane.
        bool Invert(Affine& inverse) const noexcept
        {
            const float determinant = A * D - B * C;
            if (determinant == 0.f)
            {
                return false;
            }
            const float factor = 1.f / determinant;
            inverse = { D * factor, -B * factor, -C * factor, A * factor, (C * Y - D * X) * factor, (B * X - A * Y) * factor };
            return true;
        }
    };

    // Red, green, blue and alpha, from 0 to 1, as the game canvas takes them.
    using Colour = std::array<float, 4>;

    constexpr Colour RGBA(std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha = 255) noexcept
    {
        return { static_cast<float>(red) / 255.f, static_cast<float>(green) / 255.f, static_cast<float>(blue) / 255.f, static_cast<float>(alpha) / 255.f };
    }

    // colour with its alpha by opacity.
    constexpr Colour Faded(Colour colour, float opacity) noexcept
    {
        return { colour[0], colour[1], colour[2], colour[3] * opacity };
    }

    // Each channel by the other's.
    constexpr Colour Tinted(Colour colour, Colour tint) noexcept
    {
        return { colour[0] * tint[0], colour[1] * tint[1], colour[2] * tint[2], colour[3] * tint[3] };
    }

    // A colour transform, as Flash's: each of red, green and blue by Multiply, plus Add,
    // from 0 to 1; alpha is left to the opacity.
    struct ColourTransform
    {
        std::array<float, 3> Multiply = { 1.f, 1.f, 1.f };
        std::array<float, 3> Add = { 0.f, 0.f, 0.f };

        constexpr Colour Apply(Colour colour) const noexcept
        {
            return { colour[0] * Multiply[0] + Add[0], colour[1] * Multiply[1] + Add[1], colour[2] * Multiply[2] + Add[2], colour[3] };
        }

        // This one, then outer, as a node's under its parent's.
        constexpr ColourTransform Then(const ColourTransform& outer) const noexcept
        {
            ColourTransform both;
            for (std::size_t channel = 0; channel < Multiply.size(); channel++)
            {
                both.Multiply[channel] = Multiply[channel] * outer.Multiply[channel];
                both.Add[channel] = Add[channel] * outer.Multiply[channel] + outer.Add[channel];
            }
            return both;
        }

        constexpr bool operator==(const ColourTransform&) const noexcept = default;
    };

    enum class TextAlign : std::uint8_t
    {
        Left,
        Centre,
        Right
    };

    // A font of the game's, as the title-memory address of its black::Font: 0 for the one the
    // game's 2D drawing has, as the HUD's.
    using GameFont = std::uint32_t;

    // The font text is drawn in: one of the game's, drawn through its 2D drawing, or, where
    // Native is set, one of the runtime's own, which bRunner draws natively (NativeFont).
    struct TextFont
    {
        GameFont Game = 0;
        text::NativeFont* Native = nullptr;

        constexpr TextFont() noexcept = default;

        constexpr TextFont(GameFont game) noexcept :
            Game(game)
        {
        }

        constexpr TextFont(text::NativeFont& native) noexcept :
            Native(&native)
        {
        }

        constexpr bool operator==(const TextFont&) const noexcept = default;
    };

    // Where a font's capitals stand on a line at a size, down from the line's top: its H's.
    struct CapitalBand
    {
        float Top = 0.f;
        float Height = 0.f;
    };
}
