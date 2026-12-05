#pragma once

#include <blackout/GSymbol.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <utility>
#include <vector>

namespace blackout
{
    class HookGroup;
}

namespace bjit
{
    class CallFrame;
}

namespace blackout::interface
{
    // The HUD on a widescreen TV, or hidden: the game draws the world at 16:9 there, but its HUD at
    // 4:3, which the TV stretches. Each HUD item is drawn three quarters as wide, kept at
    // its side of the screen by the anchor the player's HUD places it by; what spans the
    // whole screen is left as it is. The front end's Flash, which the game lays out for the
    // TV itself, is left alone. On the title's thread, as the game draws.
    class HUDPlacement
    {
    public:
        // Whether the HUD's drawing was hooked: where the game's code is as it expects.
        bool install(HookGroup& hooks, const GSymbolTable& symbols);

        // Draws a batch of textured rectangles in the game's place, as the frame calls it,
        // through draw, which places and draws the batch the frame's EAX and arguments then
        // describe: false where it leaves the batch as it is. On the title's thread.
        using TexturedBatch = std::function<bool(bjit::CallFrame& frame, const std::function<void()>& draw)>;

        // Before the title runs; one at most, which outlives the hooks.
        void setTexturedBatch(TexturedBatch batch)
        {
            m_Textured = std::move(batch);
        }

        // Whether the player's HUD is hidden: its items, but for the title's fade, draw
        // nothing. Before the title runs; outlives the hooks.
        void setHidden(std::function<bool()> hidden)
        {
            m_Hidden = std::move(hidden);
        }

    private:
        enum class Shape
        {
            Solid,
            Textured,
            Strip
        };

        // How the 2D drawn now is placed: from Anchor's share of the width, Narrow as wide;
        // none where Anchor is negative.
        struct Placement
        {
            float Anchor = -1.f;
            float Width = 0.f;
            float Narrow = 1.f;
        };

        void begin(bjit::CallFrame& frame);
        void drawItem(bjit::Address item);
        void drawList(bjit::CallFrame& frame);
        void batch(bjit::CallFrame& frame, Shape shape);

        TexturedBatch m_Textured;
        std::function<bool()> m_Hidden;
        // Whether the item drawn now is the title's fade.
        bool m_Fade = false;
        Placement m_Placement;
        // The player's HUD while its list draws.
        bjit::Address m_PlayerList = 0;
        // The x of the points a batch borrows, put back once it is drawn.
        std::vector<float> m_Saved;
    };
}
