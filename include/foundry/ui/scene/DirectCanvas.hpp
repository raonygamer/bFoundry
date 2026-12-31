#pragma once

#include <foundry/Export.hpp>
#include <foundry/host/render/DirectFrame.hpp>
#include <foundry/text/NativeFont.hpp>
#include <foundry/ui/scene/DrawList.hpp>

namespace foundry::ui::scene
{
    /// Converts recorded shapes and native text into a self-contained renderer submission.
    /// Keep the font and canvas on one host thread, independent of the game's scene stack.
    class FOUNDRY_API DirectCanvas
    {
    public:
        /// @param nativeFont Face used to record and replay this canvas.
        explicit DirectCanvas(text::NativeFont& nativeFont) noexcept;
        /// Builds a picture, retaining the atlas across frames whose text needs no new glyphs.
        ///
        /// @param list Commands recorded with the direct painter.
        /// @param pixels Output size in pixels.
        /// @param scale Output pixels per canvas unit.
        /// @return Complete picture or null for unsupported commands or dimensions.
        std::shared_ptr<const foundry::host::render::DirectFrame> Build(const DrawList& list, foundry::host::render::Extent pixels, float scale);

    private:
        friend class DrawList;
        /// @param command Geometry, clipping or text command.
        /// @param line Text bytes for a text command.
        /// @param path Figure of a path command, null for others.
        /// @return False for a title-only resource.
        bool Emit(const DrawList::Command& command, std::string_view line, const Path* path);
        /// @param position Pixel coordinates.
        /// @param uv Atlas coordinates in texels, defaulting to the white corner.
        void Vertex(Point position, Point uv = { 0.5f, 0.5f });
        /// @param a Upper left pixel.
        /// @param b Lower right pixel.
        /// @param uv0 Top left atlas coordinate.
        /// @param uv1 Bottom right atlas coordinate.
        void Quad(Point a, Point b, Point uv0 = { 0.5f, 0.5f }, Point uv1 = { 0.5f, 0.5f });
        /// @param offset Origin of the current line in pixels.
        void Glyphs(Point offset);

        text::NativeFont& font;                                          ///< Independent face owned by the caller.
        std::vector<text::NativeGlyph> glyphs;                           ///< Scratch line shared between text calls.
        std::vector<foundry::host::render::Rect> clips;                  ///< Intersected scissors, outermost first.
        std::shared_ptr<const foundry::host::render::DirectImage> image; ///< Last immutable upload.
        std::uint64_t revision = 0;                                      ///< Font revision of image.
        foundry::host::render::DirectFrame frame;                        ///< Picture under construction.
        std::vector<Path::Vertex> corners;                               ///< One figure's triangles, kept to reuse its storage.
        float factor = 1.f;                                              ///< Pixel scale.
        std::uint32_t colour = 0;                                        ///< Current tint in RGBA byte order.
        bool newClip = false;                                            ///< Start a new batch with the next visible primitive.
    };
}
