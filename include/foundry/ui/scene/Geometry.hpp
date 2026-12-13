#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace foundry::text
{
    class NativeFont;
}

namespace foundry::ui::scene
{
    /// A position, displacement or size in two dimensions.
    ///
    /// Scene canvas coordinates start at the top left, extend down 480 units and span the display's aspect ratio.
    struct Point
    {
        float X = 0.f; ///< Horizontal component, positive right.
        float Y = 0.f; ///< Vertical component, positive down.

        /// Offsets both coordinates.
        ///
        /// @param other Displacement to add.
        /// @return The translated point.
        constexpr Point operator+(Point other) const noexcept
        {
            return { X + other.X, Y + other.Y };
        }

        /// Computes a displacement.
        ///
        /// @param other Origin to subtract.
        /// @return The difference along each axis.
        constexpr Point operator-(Point other) const noexcept
        {
            return { X - other.X, Y - other.Y };
        }

        /// Scales uniformly about the origin.
        ///
        /// @param factor Multiplier for both coordinates.
        /// @return The scaled point.
        constexpr Point operator*(float factor) const noexcept
        {
            return { X * factor, Y * factor };
        }

        /// Scales independently along each axis.
        ///
        /// @param factor Horizontal and vertical multipliers.
        /// @return The componentwise product.
        constexpr Point Scaled(Point factor) const noexcept
        {
            return { X * factor.X, Y * factor.Y };
        }

        /// Compares both coordinates.
        ///
        /// @return True for an exact match on both axes.
        constexpr bool operator==(const Point&) const noexcept = default;
    };

    /// Axis-aligned box with a half-open hit area.
    struct Rect
    {
        float X = 0.f;      ///< Left edge.
        float Y = 0.f;      ///< Upper edge.
        float Width = 0.f;  ///< Extent to the right.
        float Height = 0.f; ///< Extent downwards.

        /// Locates the first corner.
        ///
        /// @return Top-left coordinates.
        constexpr Point GetOrigin() const noexcept
        {
            return { X, Y };
        }

        /// Measures the box.
        ///
        /// @return Width and height.
        constexpr Point GetSize() const noexcept
        {
            return { Width, Height };
        }

        /// Locates the midpoint.
        ///
        /// @return Origin plus half the size.
        constexpr Point GetCentre() const noexcept
        {
            return { X + Width * 0.5f, Y + Height * 0.5f };
        }

        /// Tests a position against the half-open box.
        ///
        /// @param point Position in the box's coordinate system.
        /// @return True inside, including the left and top edges and excluding the right and bottom.
        constexpr bool Contains(Point point) const noexcept
        {
            return point.X >= X && point.Y >= Y && point.X < X + Width && point.Y < Y + Height;
        }

        /// Compares position and size.
        ///
        /// @return True if origin and both extents agree.
        constexpr bool operator==(const Rect&) const noexcept = default;
    };

    /// Two-dimensional affine matrix acting on column points, initially the identity.
    struct Affine
    {
        float A = 1.f; ///< Horizontal contribution of a unit step to the right.
        float B = 0.f; ///< Vertical contribution of a unit step to the right.
        float C = 0.f; ///< Horizontal contribution of a unit step down.
        float D = 1.f; ///< Vertical contribution of a unit step down.
        float X = 0.f; ///< Horizontal translation.
        float Y = 0.f; ///< Vertical translation.

        /// Builds a pure offset.
        ///
        /// @param offset Displacement to apply.
        /// @return Transform preserving orientation and size.
        static constexpr Affine Translation(Point offset) noexcept
        {
            return { 1.f, 0.f, 0.f, 1.f, offset.X, offset.Y };
        }

        /// Builds a scale about the origin.
        ///
        /// @param factor Independent axis factors.
        /// @return Transform with the given diagonal.
        static constexpr Affine Scaling(Point factor) noexcept
        {
            return { factor.X, 0.f, 0.f, factor.Y, 0.f, 0.f };
        }

        /// Builds a rotation about the origin.
        ///
        /// @param radians Angle, clockwise positive on the canvas.
        /// @return Transform preserving lengths.
        static Affine Rotation(float radians) noexcept
        {
            const float cosine = std::cos(radians);
            const float sine = std::sin(radians);
            return { cosine, sine, -sine, cosine, 0.f, 0.f };
        }

        /// Composes transforms in matrix order.
        ///
        /// @param other Inner transformation.
        /// @return Transformation applying @p other first, then this matrix.
        constexpr Affine operator*(const Affine& other) const noexcept
        {
            return { A * other.A + C * other.B, B * other.A + D * other.B, A * other.C + C * other.D, B * other.C + D * other.D, A * other.X + C * other.Y + X, B * other.X + D * other.Y + Y };
        }

        /// Maps a point through the linear part and translation.
        ///
        /// @param point Coordinates in the source space.
        /// @return Coordinates in the destination space.
        constexpr Point Apply(Point point) const noexcept
        {
            return { A * point.X + C * point.Y + X, B * point.X + D * point.Y + Y };
        }

        /// Checks whether a rectangle can be drawn without cross-axis terms.
        ///
        /// @return True if both off-diagonal coefficients are zero.
        constexpr bool IsAxisAligned() const noexcept
        {
            return B == 0.f && C == 0.f;
        }

        /// Reduces the transformation to a length factor for text and stroke widths.
        ///
        /// @return Square root of the absolute area scale.
        float GetUniformScale() const noexcept
        {
            return std::sqrt(std::fabs(A * D - B * C));
        }

        /// Computes the mapping back to the source coordinates.
        ///
        /// @param inverse Destination for the inverse, unchanged on failure.
        /// @return False for a zero determinant.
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

    /// Red, green, blue and alpha, from 0 to 1, as the game canvas takes them.
    using Colour = std::array<float, 4>;

    /// Converts byte channels to normalized canvas colour.
    ///
    /// @param red Red intensity.
    /// @param green Green intensity.
    /// @param blue Blue intensity.
    /// @param alpha Opacity, defaulting to fully opaque.
    /// @return RGBA components from zero to one.
    constexpr Colour RGBA(std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha = 255) noexcept
    {
        return { static_cast<float>(red) / 255.f, static_cast<float>(green) / 255.f, static_cast<float>(blue) / 255.f, static_cast<float>(alpha) / 255.f };
    }

    /// Scales only the alpha channel.
    ///
    /// @param colour Source colour.
    /// @param opacity Opacity factor.
    /// @return Original RGB with multiplied alpha.
    constexpr Colour Faded(Colour colour, float opacity) noexcept
    {
        return { colour[0], colour[1], colour[2], colour[3] * opacity };
    }

    /// Modulates all four channels.
    ///
    /// @param colour Source colour.
    /// @param tint RGBA multipliers.
    /// @return The componentwise product.
    constexpr Colour Tinted(Colour colour, Colour tint) noexcept
    {
        return { colour[0] * tint[0], colour[1] * tint[1], colour[2] * tint[2], colour[3] * tint[3] };
    }

    /// Flash-style RGB adjustment applying a gain then an offset to each normalized channel. Opacity is handled
    /// separately.
    struct ColourTransform
    {
        /// Per-channel RGB gains applied first.
        std::array<float, 3> Multiply = { 1.f, 1.f, 1.f };
        /// RGB offsets applied after multiplication.
        std::array<float, 3> Add = { 0.f, 0.f, 0.f };

        /// Adjusts a colour without clamping the channels.
        ///
        /// @param colour Colour before adjustment.
        /// @return Transformed RGB with the original alpha.
        constexpr Colour Apply(Colour colour) const noexcept
        {
            return { colour[0] * Multiply[0] + Add[0], colour[1] * Multiply[1] + Add[1], colour[2] * Multiply[2] + Add[2], colour[3] };
        }

        /// Combines a node's colour adjustment with its parent's.
        ///
        /// @param outer Parent adjustment.
        /// @return Transform applying this one first and @p outer second.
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

        /// Compares the RGB adjustments.
        ///
        /// @return True when all gains and offsets match.
        constexpr bool operator==(const ColourTransform&) const noexcept = default;
    };

    /// Horizontal anchor used to position a line of text.
    enum class TextAlign : std::uint8_t
    {
        /// Place the beginning at the anchor.
        Left,
        /// Centre the line on the anchor.
        Centre,
        Right ///< End the line at the anchor.
    };

    /// Title address of a black::Font, zero for the font selected by the game's 2D drawing as used by the HUD.
    using GameFont = std::uint32_t;

    /// Selects a bitmap face drawn through the game or a borrowed runtime face drawn natively by bRunner.
    struct TextFont
    {
        GameFont Game = 0;                  ///< Title address of a bitmap font, zero for the game's current font.
        text::NativeFont* Native = nullptr; ///< Borrowed font taking precedence over Game when present.

        /// Uses the game's current 2D font.
        constexpr TextFont() noexcept = default;

        /// Selects a game bitmap font.
        ///
        /// @param game Title address of the font, or zero for the default.
        constexpr TextFont(GameFont game) noexcept :
            Game(game)
        {
        }

        /// Selects a font drawn by the runtime.
        ///
        /// @param native Font that must outlive measurements and draw list replays.
        constexpr TextFont(text::NativeFont& native) noexcept :
            Native(&native)
        {
        }

        /// Compares the stored font identities.
        ///
        /// @return True when both the game address and native pointer match.
        constexpr bool operator==(const TextFont&) const noexcept = default;
    };

    /// Vertical extent of a capital H measured from the top of the line at the chosen font size.
    struct CapitalBand
    {
        float Top = 0.f;    ///< Distance down from the line origin to the top of a capital H.
        float Height = 0.f; ///< Height of the capital's ink at the measured size.
    };
}
