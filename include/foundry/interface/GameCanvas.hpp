#pragma once

#include <foundry/Export.hpp>

#include <foundry/interface/artwork/PromptAtlas.hpp>
#include <foundry/text/NativeFont.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/Geometry.hpp>

#include <foundry/GPointer.hpp>

#include <runner/nv2a/NativeDraw.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

namespace foundry::interface
{
    // Draws through the game's own 2D drawing, as its HUD and menus are drawn: text in the
    // game's font, rectangles, triangles, lines and the prompts' artwork; and text in the
    // runtime's own fonts natively, through bRunner, in order with the rest, at the
    // display's resolution. Its space is the
    // game's 480 lines high and as wide as the display shows them, aspect() * 480; what it
    // draws keeps its shape on a widescreen TV. Either in a pass of its own, from begin to
    // end, or within the front end's movies' pass. On the title's thread, as the game draws.
    class HUDPlacement;

    class FOUNDRY_API GameCanvas
    {
    public:
        using Colour = std::array<float, 4>;

        // hud places the game's HUD, which leaves the canvas's own passes as they are.
        GameCanvas(PromptAtlas& atlas, HUDPlacement& hud);
        GameCanvas(const GameCanvas&) = delete;
        GameCanvas& operator=(const GameCanvas&) = delete;

        // Whether the game's drawing is as the canvas expects.
        bool available() const noexcept
        {
            return m_Available;
        }

        // The viewport's width and height, in pixels.
        static std::array<std::uint32_t, 2> viewport() noexcept;
        // The display's shape: 16:9 on a widescreen TV, 4:3 otherwise.
        static float aspect() noexcept;

        float width() const noexcept
        {
            return aspect() * 480.f;
        }

        // A pass of its own, which end ends: false where there is nothing to draw on.
        bool begin();
        void end();

        // Runs draw within the front end's movies' pass, which it leaves as it was.
        void drawInMovie(const std::function<void()>& draw);

        // Whether the game has its 2D drawing's font yet, which measure measures in where it
        // is given no font of its own.
        bool measures() const noexcept
        {
            return static_cast<bool>(font(0));
        }

        // How wide text, UTF-8, is at size, in units: within a pass or outside one. In font:
        // one of the runtime's, or the title-memory address of a black::Font of the game's, or
        // else the one the game's 2D drawing has.
        float measure(std::string_view text, float size, ui::scene::TextFont font = {});
        // Where font's capitals stand on a line at size, its H's top and height down from the
        // line's top, in units; the whole line where the font has no H.
        ui::scene::CapitalBand capitals(float size, ui::scene::TextFont font = {}) const;
        void text(std::string_view text, float x, float y, float size, Colour colour, bool shadow, ui::scene::TextFont font = {});
        void rectangle(float x, float y, float width, float height, Colour colour);

        // The atlas's image, 1 plus its index: its texture's Direct3D header, in title
        // memory, its cell on the texture, and how far to move a box it fills, by the box's
        // size, for its ink to be centred in it.
        struct AtlasImage
        {
            std::uint32_t Texture;
            SpriteRect Cell;
            float ShiftX, ShiftY;
        };

        // The image, made as the title first asks for the texture: none where it is not there.
        std::optional<AtlasImage> atlasImage(std::uint32_t image);

        // The atlas's image, 1 plus its index, its ink centred in the box.
        void sprite(std::uint32_t image, float x, float y, float width, float height, float opacity);
        void line(float x, float y, float toX, float toY, Colour colour, float width);
        void triangle(float x, float y, float bx, float by, float cx, float cy, Colour colour);
        // A triangle of the texture whose Direct3D header is at texture, in title memory: its
        // corners, then their places on the texture, as x and y pairs.
        void texturedTriangle(std::uint32_t texture, const std::array<float, 6>& corners, const std::array<float, 6>& uv, Colour colour);

        // Cuts what is drawn after it to the rectangle, in units, within the clips pushed
        // before it, until popClip, as Apt's masks cut a movie's drawing: their part in common
        // drawn into depth, with colour off, and what follows tested against it. Within a
        // pass; the pass ends them.
        void pushClip(float x, float y, float width, float height);
        void popClip();

    private:
        struct Scratch
        {
            SpriteRect Position;
            Colour Tint;
            SpriteRect UV;
            std::array<float, 2> Origin;
            std::array<float, 6> Triangle;
            std::array<float, 6> TriangleUV;
            std::array<char16_t, 512> Text;
        };

        struct ClipBox
        {
            float Left, Top, Right, Bottom;
        };

        // The render states and depth the pass had before its clips, given back as they end.
        struct UnclippedState
        {
            std::uint32_t DepthTest, DepthWrite, ColourWrite;
            float Depth;
        };

        bool prepare();
        // Sets a render state as applyMaterial next sets it on the device.
        static void setRenderState(std::uint32_t state, std::uint32_t value);
        // Draws the clips' part in common into depth, or gives the states back where none is
        // left.
        void mask();
        void endClips();
        // A rectangle, in units, as two triangles through the batch.
        void quad(const ClipBox& box);
        void bind(bjit::guest::Address material);
        // Sets the first stage's texture addressing, across and down, as applyMaterial sets
        // it: what it was.
        std::array<std::uint32_t, 2> address(std::array<std::uint32_t, 2> modes);
        // Writes text into the scratch's, as UTF-16: how many characters.
        std::size_t convert(std::string_view text);
        // Text in a font of the runtime's, onto the native batch, which the game's drawing,
        // the clips and the pass's end draw first, so that what is drawn keeps its order.
        void nativeText(std::string_view text, float x, float y, float size, Colour colour, bool shadow, text::NativeFont& font);
        void flushNative();
        // The clips' part in common, in the viewport's pixels; the whole viewport where there
        // is none.
        runner::nv2a::NativeClip nativeClip() const;
        // The font text is drawn in, and its own horizontal scale.
        GPointer<black::Font> font(std::uint32_t address) const noexcept;
        float ownScale(GPointer<black::Font> font) const noexcept;

        PromptAtlas& m_Atlas;
        HUDPlacement& m_HUD;
        bool m_Available = false;
        GPointer<Scratch> m_Scratch;
        GPointer<black::Font> m_Font;
        // Pixels a unit, and how much narrower than square a unit across is drawn.
        float m_Unit = 1.f;
        float m_Narrow = 1.f;
        // The font's own horizontal scale while a pass has narrowed it.
        float m_FontScale = 1.f;
        bool m_InPass = false;
        std::vector<ClipBox> m_Clips;
        std::optional<UnclippedState> m_Unclipped;
        // The addressing the canvas's pass found, given back as it ends.
        std::array<std::uint32_t, 2> m_Addressing = {};
        // The native batch: its font, the font's image's generation it was laid out on, and
        // its triangles, their places on the image in texels until drawn.
        text::NativeFont* m_NativeFont = nullptr;
        std::uint32_t m_NativeGeneration = 0;
        std::vector<runner::nv2a::NativeVertex> m_NativeBatch;
        std::vector<text::NativeGlyph> m_Glyphs;
    };
}
