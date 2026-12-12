#pragma once

#include <foundry/Export.hpp>

#include <bjit/guest/Memory.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <span>
#include <utility>
#include <vector>

namespace foundry
{
    class HookGroup;
}

namespace bjit::guest
{
    class CallFrame;
}

namespace foundry::interface
{
    // The HUD on a widescreen TV, or hidden: the game draws the world at 16:9 there, but its HUD at
    // 4:3, which the TV stretches. Each HUD item is drawn three quarters as wide, kept at
    // its side of the screen by the anchor the player's HUD places it by; what spans the
    // whole screen is left as it is. The front end's Flash, which the game lays out for the
    // TV itself, is left alone. The player's HUD, the Flash and the runtime's own 2D passes
    // are marked as the interface, which bRunner draws at the display's resolution. On the
    // title's thread, as the game draws.
    class FOUNDRY_API HUDPlacement
    {
    public:
        // Whether the HUD's drawing was hooked: where the game's code is as it expects.
        bool install(HookGroup& hooks);

        // Draws a batch of textured rectangles in the game's place, as the frame calls it,
        // through draw, which places and draws the batch the frame's EAX and arguments then
        // describe: false where it leaves the batch as it is. On the title's thread.
        using TexturedBatch = std::function<bool(bjit::guest::CallFrame& frame, const std::function<void()>& draw)>;

        // Before the title runs; one at most, which outlives the hooks.
        void setTexturedBatch(TexturedBatch batch)
        {
            m_Textured = std::move(batch);
        }

        // While the runtime draws a 2D pass of its own, which it lays out for the display
        // itself, as it begins and until it has ended.
        void setRuntimePass(bool drawing) noexcept
        {
            m_RuntimePass = drawing;
        }

        // Whether the player's HUD was drawn lately, and not under the title's fade, which
        // what stands over it follows.
        bool playerHUDShown() const noexcept
        {
            return Clock::now().time_since_epoch().count() < m_ShownUntil.load(std::memory_order_relaxed);
        }

        // Whether the player's HUD is hidden: its items, but for the title's fade, draw
        // nothing. Before the title runs; outlives the hooks.
        void setHidden(std::function<bool()> hidden)
        {
            m_Hidden = std::move(hidden);
        }

    private:
        using Clock = std::chrono::steady_clock;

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

        void begin(bjit::guest::CallFrame& frame);
        // The item and the stack its draw is called with.
        void drawItem(bjit::guest::Address item, bjit::guest::Address stack);
        void drawList(bjit::guest::CallFrame& frame);
        void batch(bjit::guest::CallFrame& frame, Shape shape);

        TexturedBatch m_Textured;
        std::function<bool()> m_Hidden;
        // Whether the item drawn now is the title's fade.
        bool m_Fade = false;
        bool m_RuntimePass = false;
        // While the player's HUD draws: whether it drew anything, and whether the title's
        // fade covered it.
        bool m_Rendered = false;
        bool m_Covered = false;
        std::atomic<Clock::rep> m_ShownUntil = 0;
        Placement m_Placement;
        // The player's HUD while its list draws.
        bjit::guest::Address m_PlayerList = 0;
        // The x of the points a batch borrows, put back once it is drawn.
        std::vector<float> m_Saved;
    };
}
