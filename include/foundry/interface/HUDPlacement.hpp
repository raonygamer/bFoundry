#pragma once

#include <foundry/Export.hpp>
#include <foundry/GPointer.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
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
    // TV itself, is left alone. Where the game clips an item, its scissor moves with it. The
    // player's HUD, the Flash and the runtime's own 2D passes
    // are marked as the interface, which bRunner draws at the display's resolution. On the
    // title's thread, as the game draws.
    class FOUNDRY_API HUDPlacement
    {
    public:
        // Whether the HUD's drawing was hooked: where the game's code is as it expects.
        bool Install(HookGroup& hooks);

        // Draws a batch of textured rectangles in the game's place, as the frame calls it,
        // through draw, which places and draws the batch the frame's EAX and arguments then
        // describe: false where it leaves the batch as it is. On the title's thread.
        using TexturedBatch = std::function<bool(bjit::guest::CallFrame& frame, const std::function<void()>& draw)>;

        // Before the title runs; one at most, which outlives the hooks.
        void SetTexturedBatch(TexturedBatch batch)
        {
            textured = std::move(batch);
        }

        // While the runtime draws a 2D pass of its own, which it lays out for the display
        // itself, as it begins and until it has ended.
        void SetRuntimePass(bool drawing) noexcept
        {
            runtimePass = drawing;
        }

        // Whether the player's HUD was drawn lately, and not under the title's fade, which
        // what stands over it follows.
        bool IsPlayerHUDShown() const noexcept
        {
            return Clock::now().time_since_epoch().count() < shownUntil.load(std::memory_order_relaxed);
        }

        // Whether the player's HUD is hidden: its items, but for the title's fade, draw
        // nothing. Before the title runs; outlives the hooks.
        void SetHidden(std::function<bool()> hiddenQuery)
        {
            hidden = std::move(hiddenQuery);
        }

    private:
        using Clock = std::chrono::steady_clock;

        enum class Shape
        {
            Solid,
            Textured,
            Strip
        };

        /// The current 2D pass's screen placement and sprite sampling, independent of each other.
        struct Placement
        {
            float Anchor = -1.f;   ///< Fraction of the width kept fixed, negative for no repositioning.
            float Width = 0.f;     ///< Viewport width in the game's pixels.
            float PixelSize = 1.f; ///< Width of one interface pixel in the sprite's original space.
        };

        // The corners of what the game clips to, least then most, each {x, y} on the screen.
        struct ClipCorners
        {
            std::array<float, 2> Least = {};
            std::array<float, 2> Most = {};
        };

        // Whether active moves x, on the screen: centred, only what lies within the screen,
        // so that what spans it stays whole.
        static bool IsPlaced(const Placement& active, float x) noexcept;
        /// Narrows a widescreen HUD item's position about its anchor.
        ///
        /// @param active The item's placement in the viewport.
        /// @param x The original horizontal position in pixels.
        /// @return The horizontal position after compensating for widescreen stretching.
        static float Place(const Placement& active, float x) noexcept;

        /// Sets the placement and sampling density for the 2D pass the game begins.
        ///
        /// @param frame The call to Draw2D::Begin.
        /// @note The player's HUDList::Draw calls Begin before drawing its items (USA 0xDA4C4).
        void Begin(bjit::guest::CallFrame& frame);
        // The item and the stack its draw is called with.
        void DrawItem(bjit::guest::Address item, bjit::guest::Address stack);
        void DrawList(bjit::guest::CallFrame& frame);
        /// Places a batch and adjusts the player's sprite coordinates for the interface resolution.
        ///
        /// @param frame The game's call with the points and texture coordinates it lends the batch.
        /// @param shape How the batch interprets those points.
        void Batch(bjit::guest::CallFrame& frame, Shape shape);
        // Keeps the corners the game clips to, as Draw2D::Clip is called.
        void SetClip(bjit::guest::CallFrame& frame);
        // Clips to the game's corners as active places what is drawn now, where the game
        // clips to a rectangle and its scissor is not placed so already.
        void PlaceClip(const Placement& active);

        TexturedBatch textured;
        std::function<bool()> hidden;
        // Whether the item drawn now is the title's fade.
        bool fade = false;
        bool runtimePass = false;
        // While the player's HUD draws: whether it drew anything, and whether the title's
        // fade covered it.
        bool rendered = false;
        bool covered = false;
        std::atomic<Clock::rep> shownUntil = 0;
        Placement placement;
        // The player's HUD while its list draws.
        bjit::guest::Address playerList = 0;
        /// Original texture coordinates and horizontal positions, stacked for nested batches.
        std::vector<float> saved;
        // What the game last clipped to, and the anchor its scissor is placed for: negative
        // while it stands as the game set it.
        ClipCorners clip;
        float clipAnchor = -1.f;
        // While the scissor is placed, through the game's Draw2D::Clip.
        bool placingClip = false;
        // The placed corners, in the game's memory, made as first needed.
        GPointer<ClipCorners> placedClip;
    };
}
