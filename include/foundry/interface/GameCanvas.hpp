#pragma once

#include <foundry/Export.hpp>

#include <foundry/interface/artwork/PromptAtlas.hpp>
#include <foundry/text/NativeFont.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/scene/Path.hpp>

#include <foundry/GPointer.hpp>

#include <foundry/host/render/NativeImage.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

namespace foundry::display
{
    class MaterialImages;
}

namespace foundry::interface
{
    class HUDPlacement;

    /// Draws on the native frame surface or through the stock game's 2D drawing.
    ///
    /// It draws text in the game's font, rectangles, triangles, lines and the prompts' artwork;
    /// and text in the runtime's own fonts natively, through bRunner, in order with the rest, at
    /// the display's resolution. Its space is the game's 480 lines high and as wide as the
    /// display shows them, GetAspect() * 480; what it draws keeps its shape on a widescreen TV.
    /// It draws either in a pass of its own, from Begin() to End(), or within the front end's
    /// movies' pass, through DrawInMovie().
    ///
    /// @note On the title's thread, as the game draws.
    class FOUNDRY_API GameCanvas
    {
    public:
        /// A colour as red, green, blue and alpha, each from 0 to 1.
        using Colour = std::array<float, 4>;

        /// Makes a canvas over the game's 2D drawing.
        ///
        /// @param promptAtlas The prompts' artwork, which Sprite() draws from.
        /// @param placement Places the game's HUD, which leaves the canvas's own passes as they
        ///        are.
        GameCanvas(PromptAtlas& promptAtlas, HUDPlacement& placement);
        /// Retires the image figures are tinted through.
        ~GameCanvas();
        /// Keeps the active drawing pass and guest scratch storage bound to one canvas.
        GameCanvas(const GameCanvas&) = delete;
        /// Keeps the active drawing pass and guest scratch storage bound to one canvas.
        GameCanvas& operator=(const GameCanvas&) = delete;

        /// Select native drawing before the first pass.
        /// @param images Shared texture working set valid through the last pass.
        void SetNativeImages(display::MaterialImages& images) noexcept
        {
            nativeImages = &images;
            available = true;
        }

        /// Whether the game's drawing is as the canvas expects.
        ///
        /// @return False where one of the game's 2D drawing functions or states it draws
        ///         through was not found; then the canvas draws nothing.
        bool IsAvailable() const noexcept
        {
            return available;
        }

        /// The viewport's width and height, in pixels.
        ///
        /// @return The game's active viewport's size.
        static std::array<std::uint32_t, 2> GetViewport() noexcept;
        /// The display's shape.
        ///
        /// @return 16:9 on a widescreen TV, 4:3 otherwise.
        static float GetAspect() noexcept;

        /// The canvas's width, in units.
        ///
        /// @return GetAspect() * 480.
        float GetWidth() const noexcept
        {
            return GetAspect() * 480.f;
        }

        /// Starts a pass of its own, which End() ends.
        ///
        /// @return False where there is nothing to draw on: the game has no 2D drawing font yet,
        ///         the viewport is empty or the canvas is unavailable. Then End() must not be
        ///         called.
        bool Begin();
        /// Ends the pass Begin() started, drawing what is batched and giving the game's states
        /// back.
        void End();

        /// Runs @p draw within the front end's movies' pass, which it leaves as it was.
        ///
        /// @param draw Draws on the canvas; not run where there is nothing to draw on.
        void DrawInMovie(const std::function<void()>& draw);

        /// Whether the game has its 2D drawing's font yet.
        ///
        /// @return True where Measure() has a font to measure in when it is given none of its
        ///         own.
        bool Measures() const noexcept
        {
            return static_cast<bool>(Font(0));
        }

        /// How wide text is at a size, within a pass or outside one.
        ///
        /// @param text The text, as UTF-8.
        /// @param size The text's size, in units.
        /// @param font One of the runtime's fonts, or the title-memory address of a black::Font
        ///        of the game's, or else the one the game's 2D drawing has.
        /// @return The width in units; 0 where there is no font.
        float Measure(std::string_view text, float size, ui::scene::TextFont font = {});
        /// Where a font's capitals stand on a line at a size.
        ///
        /// @param size The text's size, in units.
        /// @param font The font, chosen as Measure()'s is.
        /// @return The H's top and height down from the line's top, in units; the whole line
        ///         where the font has no H.
        ui::scene::CapitalBand Capitals(float size, ui::scene::TextFont font = {}) const;
        /// Draws text.
        ///
        /// @param text The text, as UTF-8; in a font of the game's, what does not fit in 511
        ///        UTF-16 code units is left out.
        /// @param x The line's left, in units.
        /// @param y The line's top, in units.
        /// @param size The text's size, in units.
        /// @param colour The text's colour.
        /// @param shadow Whether a black shadow is drawn a unit down and right of it first.
        /// @param font The font, chosen as Measure()'s is.
        /// @note Text in one of the runtime's fonts is drawn only within a pass.
        void Text(std::string_view text, float x, float y, float size, Colour colour, bool shadow, ui::scene::TextFont font = {});
        /// Fills a rectangle.
        ///
        /// @param x The rectangle's left, in units.
        /// @param y The rectangle's top, in units.
        /// @param width The rectangle's width, in units.
        /// @param height The rectangle's height, in units.
        /// @param colour Its colour.
        void Rectangle(float x, float y, float width, float height, Colour colour);

        /// One of the atlas's images, as the canvas draws it.
        struct AtlasImage
        {
            std::uint32_t Texture; ///< The title-memory address of its texture's Direct3D header.
            SpriteRect Cell;       ///< Its cell on the texture, from 0 to 1.
            float ShiftX,          ///< Fraction of the box width to shift the image to centre its ink.
                ShiftY;            ///< Fraction of the box height to shift the image to centre its ink.
        };

        /// One of the atlas's images, its texture made as the title first asks for it.
        ///
        /// @param image The image's index plus 1.
        /// @return None where @p image is 0 or past the atlas, or the atlas has no texture.
        std::optional<AtlasImage> GetAtlasImage(std::uint32_t image);

        /// Draws one of the atlas's images in a box, its ink centred in it.
        ///
        /// @param image The image's index plus 1; nothing is drawn where it has none.
        /// @param x The box's left, in units.
        /// @param y The box's top, in units.
        /// @param width The box's width, in units.
        /// @param height The box's height, in units.
        /// @param opacity Its opacity, from 0 to 1.
        void Sprite(std::uint32_t image, float x, float y, float width, float height, float opacity);
        /// Draws a line, as a rectangle or two triangles.
        ///
        /// @param x The line's start across, in units.
        /// @param y The line's start down, in units.
        /// @param toX The line's end across, in units.
        /// @param toY The line's end down, in units.
        /// @param colour Its colour.
        /// @param width Its thickness, in units; nothing is drawn where it or the line's length
        ///        is not above 0.
        void Line(float x, float y, float toX, float toY, Colour colour, float width);
        /// Fills a triangle.
        ///
        /// @param x The first corner across, in units.
        /// @param y The first corner down, in units.
        /// @param bx The second corner across, in units.
        /// @param by The second corner down, in units.
        /// @param cx The third corner across, in units.
        /// @param cy The third corner down, in units.
        /// @param colour Its colour.
        void Triangle(float x, float y, float bx, float by, float cx, float cy, Colour colour);
        /// Draws a triangle of a texture.
        ///
        /// @param texture The title-memory address of the texture's Direct3D header.
        /// @param corners The corners, in units, as x and y pairs.
        /// @param uv The corners' places on the texture, as x and y pairs.
        /// @param colour The tint the texture is drawn with.
        void TexturedTriangle(std::uint32_t texture, const std::array<float, 6>& corners, const std::array<float, 6>& uv, Colour colour);

        /// Fills a figure through bRunner's renderer, its edges fading over one pixel of the interface.
        ///
        /// Without a presentation the title's own triangles draw it, with hard edges.
        ///
        /// @param path The figure.
        /// @param transform From its units to the canvas's.
        /// @param colour The colour it is filled with.
        void Fill(const ui::scene::Path& path, const ui::scene::Affine& transform, Colour colour);

        /// Draws a presentation image in batch order without allocating a texture in title memory.
        ///
        /// @param image Live Presentation::CreateNativeImage handle.
        /// @param corners Top left, top right and bottom left of the transformed rectangle.
        /// @param colour Modulation in RGBA order.
        void NativeImage(std::uint32_t image, const std::array<float, 6>& corners, Colour colour);

        /// Cuts what is drawn after it to a rectangle, within the clips pushed before it, until
        /// PopClip().
        ///
        /// Native drawing intersects scissors. The stock path uses Apt depth masks.
        ///
        /// @param x The rectangle's left, in units.
        /// @param y The rectangle's top, in units.
        /// @param width The rectangle's width, in units.
        /// @param height The rectangle's height, in units.
        /// @note Within a pass only, and ignored outside one; the pass's end ends its clips.
        void PushClip(float x, float y, float width, float height);
        /// Ends the clip PushClip() pushed last; ignored where there is none or outside a pass.
        void PopClip();

    private:
        /// What the game's drawing functions read their arguments from, in title memory.
        struct Scratch
        {
            SpriteRect Position;             ///< A rectangle's corners, in the viewport's pixels.
            Colour Tint;                     ///< The colour drawn with.
            SpriteRect UV;                   ///< A rectangle's corners' places on its texture.
            std::array<float, 2> Origin;     ///< The origin the batch's vertices are offset by, kept at 0.
            std::array<float, 6> Triangle;   ///< A triangle's corners, in the viewport's pixels.
            std::array<float, 6> TriangleUV; ///< A triangle's corners' places on its texture.
            std::array<char16_t, 512> Text;  ///< Text as UTF-16, ended by a 0.
        };

        /// A clip's rectangle, in units.
        struct ClipBox
        {
            float Left, ///< Minimum horizontal position.
                Top,    ///< Minimum vertical position.
                Right,  ///< Maximum horizontal position.
                Bottom; ///< Maximum vertical position.
        };

        /// The render states and depth the pass had before its clips, given back as they end.
        struct UnclippedState
        {
            std::uint32_t DepthTest, ///< Depth comparison function before clipping.
                DepthWrite,          ///< Depth write enable before clipping.
                ColourWrite;         ///< Colour write mask before clipping.
            float Depth;             ///< The depth the game's batch draws at.
        };

        /// Readies the scratch and the units for a pass.
        ///
        /// @return False where the canvas is unavailable, the viewport is empty or the scratch
        ///         could not be allocated.
        bool Prepare();
        /// Sets a render state as ApplyMaterial next sets it on the device.
        ///
        /// @param state The render state's index.
        /// @param value Its value.
        static void SetRenderState(std::uint32_t state, std::uint32_t value);
        /// Draws the clips' part in common into depth, or gives the states back where none is
        /// left.
        void Mask();
        /// Ends the pass's clips, giving the states back.
        void EndClips();
        /// Fills a rectangle as two triangles through the batch, which it then draws.
        ///
        /// @param box The rectangle, in units.
        void Quad(const ClipBox& box);
        /// Makes a material the game's 2D drawing's, drawing what is batched first where it
        /// changes.
        ///
        /// @param material The title-memory address of a texture's Direct3D header, or 0 for
        ///        none.
        void Bind(bjit::guest::Address material);
        /// Sets the first stage's texture addressing, across and down, as ApplyMaterial sets it.
        ///
        /// @param modes The addressing modes across and down.
        /// @return The modes it had.
        std::array<std::uint32_t, 2> Address(std::array<std::uint32_t, 2> modes);
        /// Converts a line into a reusable UTF-16 buffer.
        ///
        /// @param text The text, as UTF-8; what does not fit is left out.
        /// @param buffer Destination including space for the terminator.
        /// @return How many UTF-16 code units it wrote.
        static std::size_t Convert(std::string_view text, std::array<char16_t, 512>& buffer);
        /// Puts text in a font of the runtime's onto the native batch.
        ///
        /// The game's drawing, the clips and the pass's end draw the batch first, so that what is
        /// drawn keeps its order.
        ///
        /// @param text The text, as UTF-8.
        /// @param x The line's left, in units.
        /// @param y The line's top, in units.
        /// @param size The text's size, in units.
        /// @param colour The text's colour.
        /// @param shadow Whether a black shadow is drawn a unit down and right of it first.
        /// @param runtimeFont The font.
        void NativeText(std::string_view text, float x, float y, float size, Colour colour, bool shadow, text::NativeFont& runtimeFont);
        /// Record a bitmap line from BLACK's glyph metrics.
        /// @param face Title font and texture.
        /// @param line Converted text.
        /// @param x First glyph position in canvas units.
        /// @param y Line origin in canvas units.
        /// @param size Line height in canvas units.
        /// @param colour RGBA tint.
        /// @param shadow Whether to prepend a one-unit shadow.
        void BitmapText(const black::Font& face, std::u16string_view line, float x, float y, float size, Colour colour, bool shadow);
        /// Begin or extend an ordered run of native canvas triangles.
        /// @param texture Title texture header address or zero for solid colour.
        void SelectTexture(std::uint32_t texture);
        /// @return Whether the solid fill texture is resident or scheduled for upload.
        bool PrepareWhite();
        /// Append a rectangle to the selected run.
        /// @param box Opposite corners in logical pixels.
        /// @param uv Normalized texture bounds.
        /// @param tint Packed RGBA multiplier.
        void AppendQuad(SpriteRect box, SpriteRect uv, std::uint32_t tint);
        /// Draws the native text and figures through bRunner and empties their batches.
        ///
        /// At most one of the two holds anything, since each starts by drawing the other.
        void FlushNative();
        /// The clips' part in common, in the viewport's pixels.
        ///
        /// @return The whole viewport where there is no clip.
        host::render::NativeClip GetNativeClip() const;
        /// The game font text is drawn in.
        ///
        /// @param address The title-memory address of a black::Font, or 0 for the pass's font,
        ///        or outside a pass the game's 2D drawing's.
        /// @return The font; null where @p address is 0 and the game has none yet.
        GPointer<black::Font> Font(std::uint32_t address) const noexcept;
        /// A game font's own horizontal scale, the one in units.
        ///
        /// @param gameFont The font.
        /// @return Its scale before a pass narrowed it.
        float OwnScale(GPointer<black::Font> gameFont) const noexcept;

        display::MaterialImages* nativeImages = nullptr; ///< Shared with BLACK during native recording.
        std::uint32_t batchTexture = 0;                  ///< Title image for the active triangle run, zero for solid colour.
        PromptAtlas& atlas;                              ///< The prompts' artwork.
        HUDPlacement& hud;                               ///< Told when the canvas's own passes start and end.
        bool available = false;                          ///< Whether the game's drawing is as the canvas expects.
        GPointer<Scratch> scratch;                       ///< The game's drawing's arguments, made as first needed.
        GPointer<black::Font> font;                      ///< The game's 2D drawing's font, as the pass found it.
        /// Pixels a unit.
        float unit = 1.f;
        /// How much narrower than square a unit across is drawn.
        float narrow = 1.f;
        /// The font's own horizontal scale while a pass has narrowed it.
        float fontScale = 1.f;
        bool inPass = false;                     ///< Whether a pass is drawing.
        std::vector<ClipBox> clips;              ///< The clips pushed, innermost last.
        std::optional<UnclippedState> unclipped; ///< What the clips change, while there are any.
        /// The addressing the canvas's pass found, given back as it ends.
        std::array<std::uint32_t, 2> addressing = {};
        /// The native batch's font.
        text::NativeFont* nativeFont = nullptr;
        /// The generation of the font's image the native batch was laid out on.
        std::uint32_t nativeGeneration = 0;
        /// The native batch's triangles, their places on the image in texels until drawn.
        std::vector<host::render::NativeVertex> nativeBatch;
        std::vector<text::NativeGlyph> glyphs; ///< A line's glyphs, kept to reuse its storage.
        /// A single white texel that figures are tinted through, 0 until the first is drawn.
        std::uint32_t white = 0;
        std::vector<host::render::NativeVertex> figureBatch; ///< Figures not drawn yet, in the viewport's pixels.
        std::vector<ui::scene::Path::Vertex> figureVertices; ///< One figure's triangles, kept to reuse its storage.
    };
}
