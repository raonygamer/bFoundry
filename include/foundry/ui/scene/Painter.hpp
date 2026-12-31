#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/scene/Path.hpp>

#include <cstdint>
#include <memory>
#include <string_view>

namespace foundry::interface
{
    class GameCanvas;
}

namespace foundry::ui::scene
{
    class ButtonGlyphs;
    class DrawList;

    /// Records a scene's drawing into the frame's list for replay after every scene has drawn.
    ///
    /// Shapes follow the full transform. Text is positioned and scaled but remains upright because the game's
    /// text drawing does not rotate glyphs.
    ///
    /// @note Use during scene drawing on the title's thread. Recording defers output until the stack replays the
    ///       list through the game canvas.
    class FOUNDRY_API Painter
    {
    public:
        /// Starts with an identity transform and full opacity, borrowing its services.
        ///
        /// @param drawList Destination for recorded commands.
        /// @param gameCanvas Canvas providing measurements, image lookup and width.
        /// @param glyphDrawer Optional artwork resolver, null to omit button glyphs.
        Painter(DrawList& drawList, interface::GameCanvas& gameCanvas, const ButtonGlyphs* glyphDrawer = nullptr) noexcept;
        /// Records a direct host scene without touching title textures, fonts or render state.
        ///
        /// @param drawList Storage for geometry and native text.
        /// @param size Logical drawing extent.
        /// @param nativeFont Host face used for measurement and text.
        Painter(DrawList& drawList, Point size, text::NativeFont& nativeFont) noexcept;
        /// Keeps recording state tied to one painter.
        Painter(const Painter&) = delete;
        /// Prevents redirecting an active recording.
        Painter& operator=(const Painter&) = delete;

        /// Queries the current canvas span.
        ///
        /// @return Width in canvas units for the display aspect.
        float GetWidth() const noexcept;

        /// Reads the vertical canvas extent.
        ///
        /// @return Height in canvas units.
        float GetHeight() const noexcept
        {
            return extent.Y;
        }

        /// Reads the current mapping.
        ///
        /// @return The painter's local-to-canvas transform.
        const Affine& GetTransform() const noexcept
        {
            return transform;
        }

        /// Replaces the mapping for subsequent shapes and text.
        ///
        /// @param matrix Local-to-canvas matrix.
        void SetTransform(const Affine& matrix) noexcept
        {
            transform = matrix;
        }

        /// Reads the current fade.
        ///
        /// @return Factor multiplying each tinted alpha.
        float GetOpacity() const noexcept
        {
            return opacity;
        }

        /// Sets the fade applied to subsequent drawing.
        ///
        /// @param level Alpha multiplier, normally zero to one.
        void SetOpacity(float level) noexcept
        {
            opacity = level;
        }

        /// Reads the adjustment applied after tinting.
        ///
        /// @return The painter's current RGB transformation.
        const ColourTransform& GetColourTransform() const noexcept
        {
            return colourTransform;
        }

        /// Replaces the RGB transformation applied after tinting.
        ///
        /// @param adjustment Gains and offsets for subsequent colours.
        void SetColourTransform(const ColourTransform& adjustment) noexcept
        {
            colourTransform = adjustment;
        }

        /// Reads the modulation applied before RGB adjustment.
        ///
        /// @return Current RGBA multipliers.
        Colour GetTint() const noexcept
        {
            return tint;
        }

        /// Replaces the modulation for subsequent drawing.
        ///
        /// @param colour Per-channel RGBA multipliers.
        void SetTint(Colour colour) noexcept
        {
            tint = colour;
        }

        /// Fills a positive-size box, using triangles for rotation or shear.
        ///
        /// @param rect Local rectangle.
        /// @param colour RGBA colour before painter adjustments.
        void Rectangle(const Rect& rect, Colour colour);
        /// Draws an inner border limited to half the smaller dimension.
        ///
        /// @param rect Local rectangle.
        /// @param colour RGBA colour before painter adjustments.
        /// @param thickness Stroke width in local units.
        void Outline(const Rect& rect, Colour colour, float thickness);
        /// Records a line with thickness scaled by the transform's uniform scale.
        ///
        /// @param from First endpoint.
        /// @param to Second endpoint.
        /// @param colour RGBA colour before painter adjustments.
        /// @param thickness Stroke width in local units.
        void Line(Point from, Point to, Colour colour, float thickness);
        /// Fills a triangle after transforming each vertex.
        ///
        /// @param a First vertex.
        /// @param b Second vertex.
        /// @param c Third vertex.
        /// @param colour RGBA colour before painter adjustments.
        void Triangle(Point a, Point b, Point c, Colour colour);
        /// Maps a texture onto a triangle, skipping a zero texture address.
        ///
        /// @param texture Title address of a Direct3D texture header valid through replay.
        /// @param corners Three positions in drawing order.
        /// @param uv Corresponding texture coordinates from zero to one across and down.
        /// @param colour RGBA colour before painter adjustments.
        void TexturedTriangle(std::uint32_t texture, const std::array<Point, 3>& corners, const std::array<Point, 3>& uv, Colour colour);

        /// Fills a figure with smooth edges, whatever the transform.
        ///
        /// @param path Figure shared with the recording, skipped where null or empty.
        /// @param at Where its origin goes in local coordinates.
        /// @param scale Size of its units in local ones on each axis.
        /// @param colour RGBA colour before painter adjustments.
        void Fill(std::shared_ptr<const Path> path, Point at, Point scale, Colour colour);

        /// Displays a host image in a title scene, with the current transform, clip and opacity.
        ///
        /// @param image Presentation::CreateNativeImage handle kept alive through replay.
        /// @param box Local rectangle for the full image.
        /// @param colour RGBA modulation before painter adjustments.
        void NativeImage(std::uint32_t image, const Rect& box, Colour colour);

        /// Centres an atlas image's ink in the box, skipping missing images and empty boxes.
        ///
        /// @param image One-based PromptAtlas image ID.
        /// @param box Local destination box.
        /// @param colour RGBA colour before painter adjustments.
        void Image(std::uint32_t image, const Rect& box, Colour colour);
        /// Records the active device's artwork when the prompt provider has it.
        ///
        /// @param button Button in console order.
        /// @param key Keyboard artwork name.
        /// @param box Local destination box.
        /// @param colour RGBA colour before painter adjustments.
        void Glyph(std::int32_t button, std::string_view key, const Rect& box, Colour colour);

        /// Intersects subsequent drawing with the axis-aligned bounds of the transformed box.
        ///
        /// @param box Local clip until the matching PopClip.
        void PushClip(const Rect& box);
        /// Restores the clip preceding the most recent PushClip.
        void PopClip();

        /// Measures a line independently of the painter transform.
        ///
        /// @param text UTF-8 line.
        /// @param size Font size in drawing units.
        /// @param font Font to use, borrowing any native face through replay.
        /// @return Untransformed width, zero if the game font or measurement scratch is unavailable.
        float Measure(std::string_view text, float size, TextFont font = {}) const;
        /// Locates a font's capital letters before transformation.
        ///
        /// @param size Font size in drawing units.
        /// @param font Font to use, borrowing any native face through replay.
        /// @return Vertical band from the line top, falling back to the full size for a missing game capital H.
        CapitalBand Capitals(float size, TextFont font = {}) const;
        /// Records an upright line after alignment, skipping empty or transparent text.
        ///
        /// @param text UTF-8 line.
        /// @param at Top of the line and horizontal alignment anchor.
        /// @param size Font size in drawing units.
        /// @param colour RGBA colour before painter adjustments.
        /// @param align Which part of the line coincides with the horizontal anchor.
        /// @param shadow Whether to draw a shadow.
        /// @param font Font to use, borrowing any native face through replay.
        void Text(std::string_view text, Point at, float size, Colour colour, TextAlign align = TextAlign::Left, bool shadow = false, TextFont font = {});

    private:
        /// Checks the combined fade before recording.
        ///
        /// @param colour RGBA colour before painter adjustments.
        /// @return True for positive resulting alpha.
        bool IsVisible(Colour colour) const noexcept
        {
            return colour[3] * tint[3] * opacity > 0.f;
        }

        /// Tints, adjusts RGB and fades a source colour.
        ///
        /// @param colour RGBA colour before painter adjustments.
        /// @return Final RGBA for the draw list.
        Colour Shown(Colour colour) const noexcept;

        DrawList& list;                          ///< Borrowed command buffer for this recording.
        interface::GameCanvas* canvas = nullptr; ///< Title artwork and measurements, absent in direct mode.
        Point extent = { 0.f, 480.f };           ///< Direct scene span or game reference height.
        text::NativeFont* directFont = nullptr;  ///< Independent host face for direct mode.
        const ButtonGlyphs* glyphs;              ///< Optional borrowed prompt artwork provider.
        Affine transform;                        ///< Mapping applied to local drawing coordinates.
        float opacity = 1.f;                     ///< Final multiplier on tinted alpha.
        /// Multipliers applied before colour adjustment.
        Colour tint = { 1.f, 1.f, 1.f, 1.f };
        ColourTransform colourTransform; ///< RGB adjustment applied after tinting.
    };
}
