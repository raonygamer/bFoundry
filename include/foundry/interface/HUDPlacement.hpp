#pragma once

#include <foundry/Export.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/ui/scene/Geometry.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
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
    /// Hides BLACK's player gauges, controls and reticle for one view's lifetime.
    /// Overlapping requests leave the user's visibility setting and screen fades intact.
    class FOUNDRY_API HUDSuppression
    {
    public:
        /// Begins one independent request to hide the player HUD.
        HUDSuppression() noexcept;
        /// Releases only this view's request.
        ~HUDSuppression();
        HUDSuppression(const HUDSuppression&) = delete;
        HUDSuppression& operator=(const HUDSuppression&) = delete;
    };

    /// Places the player's HUD in proportion on wide displays and marks high-resolution interface passes.
    ///
    /// @note The HUD on a widescreen TV, or hidden: the game draws the world at 16:9 there, but its HUD at 4:3,
    ///       which the TV stretches. Each HUD item is drawn three quarters as wide, kept at its side of the
    ///       screen by the anchor the player's HUD places it by; what spans the whole screen is left as it is.
    ///       The front end's Flash, which the game lays out for the TV itself, is left alone. Where the game
    ///       clips an item, its scissor moves with it. The player's HUD, the Flash and the runtime's own 2D
    ///       passes are marked as the interface, which bRunner draws at the display's resolution. On the title's
    ///       thread, as the game draws.
    class FOUNDRY_API HUDPlacement
    {
    public:
        static constexpr std::int32_t LeastReticlePercent = 25; ///< Smallest size of the reticle.
        static constexpr std::int32_t MostReticlePercent = 100; ///< The reticle at the game's own size.
        static constexpr std::int32_t ReticlePercentStep = 5;   ///< Between two sizes the options offer.

        /// Hooks HUD lists, clips and 2D batches after verifying their sites.
        ///
        /// @param hooks Group keeping the hooks alive while this placement object exists.
        /// @return False when a required drawing symbol or instruction pattern is missing.
        bool Install(HookGroup& hooks);

        /// Draws a batch of textured rectangles in the game's place, as the frame calls it, through draw, which
        /// places and draws the batch the frame's EAX and arguments then describe: false where it leaves the
        /// batch as it is. On the title's thread.
        using TexturedBatch = std::function<bool(bjit::guest::CallFrame& frame, const std::function<void()>& draw)>;

        /// Installs a single interceptor for textured rectangles before the title runs.
        ///
        /// @param batch Handler retained for the duration of the hooks, or empty for ordinary drawing.
        void SetTexturedBatch(TexturedBatch batch)
        {
            textured = std::move(batch);
        }

        /// Marks the runtime's own pass as already laid out for this display.
        ///
        /// @param drawing True before beginning the pass and false after ending it.
        void SetRuntimePass(bool drawing) noexcept
        {
            runtimePass = drawing;
        }

        /// Checks the recent visibility window used by HUD overlays.
        ///
        /// @return True until the most recent uncovered player draw expires or a hidden or covered list clears
        ///         it.
        bool IsPlayerHUDShown() const noexcept
        {
            return Clock::now().time_since_epoch().count() < shownUntil.load(std::memory_order_relaxed);
        }

        /// The health and weapon panels of one frame, as something else is to draw them.
        struct Panels
        {
            /// Red, green, blue and opacity of the title's fade, which it draws over them.
            std::array<float, 4> Fade = {};
        };

        /// Leaves the health and weapon panels to the runtime, or gives them back to the title.
        ///
        /// @param replaced Whether the title's HUD is drawn without them from the next frame.
        /// @note Their updates go on. On the title's thread, or before it runs.
        void SetPanelsReplaced(bool replaced) noexcept
        {
            panelsReplaced = replaced;
        }

        /// Tells once for each frame whether the title would have drawn its panels.
        ///
        /// @return The panels of the frame being finished, or nothing where the title's HUD did not draw or shows none
        ///         now, as through a scope, in a cinematic or while hidden.
        /// @note On the title's thread, after the HUD drew.
        std::optional<Panels> TakePanels() noexcept
        {
            return std::exchange(panels, std::nullopt);
        }

        /// Bounds of visible text in the upper half of the player's last HUD pass.
        ///
        /// @return Normalized viewport coordinates, or an empty rectangle when no caption was drawn.
        static ui::scene::Rect GetUpperCaption() noexcept;

        /// Supplies a predicate suppressing the player's batches while preserving the full-screen fade.
        ///
        /// @param hiddenQuery Query installed before the title runs and valid for the lifetime of the hooks.
        void SetHidden(std::function<bool()> hiddenQuery)
        {
            hidden = std::move(hiddenQuery);
        }

        /// @return Whether a temporary view or the user's setting currently hides player batches.
        bool IsHidden() const;

        /// Checks whether the player's reticle can be told from the rest of the HUD.
        ///
        /// @return True once Install has found the reticle's code.
        bool CanSizeReticle() const noexcept
        {
            return reticleFound;
        }

        /// Sizes the player's reticle around its middle from the next frame the HUD draws.
        ///
        /// @param percent Share of the game's own size, clamped between LeastReticlePercent and MostReticlePercent.
        /// @note Safe to set while the game runs.
        static void SetReticlePercent(std::int32_t percent) noexcept;
        /// Reads the size last set.
        ///
        /// @return Share of the game's own size, MostReticlePercent unless set.
        static std::int32_t GetReticlePercent() noexcept;

    private:
        /// Monotonic time base for the visibility window.
        using Clock = std::chrono::steady_clock;

        /// Determines how a batch counts points and whether it supplies texture coordinates.
        enum class Shape
        {
            Solid,    ///< Pairs of opposite corners with no texture.
            Textured, ///< Pairs of opposite corners with corresponding UVs.
            Strip     ///< One point and UV pair per vertex in a triangle strip.
        };

        /// The current 2D pass's screen placement and sprite sampling, independent of each other.
        struct Placement
        {
            float Anchor = -1.f;   ///< Fraction of the width kept fixed, negative for no repositioning.
            float Width = 0.f;     ///< Viewport width in the game's pixels.
            float PixelSize = 1.f; ///< Width of one interface pixel in the sprite's original space.
        };

        /// The corners of what the game clips to, least then most, each {x, y} on the screen.
        struct ClipCorners
        {
            std::array<float, 2> Least = {}; ///< Minimum screen coordinates.
            std::array<float, 2> Most = {};  ///< Maximum screen coordinates.
        };

        /// Checks whether a horizontal position follows its anchor.
        ///
        /// @param active Placement of the current item.
        /// @param x Position including the batch offset.
        /// @return True for side anchors and for interior points at the centre anchor, preserving full-width
        ///         shapes.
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
        /// Identifies the full-screen fade and the reticle, and finds the item's frame among the player's anchored
        /// components.
        ///
        /// @param item Guest address of the HUDItem entering its draw callback.
        /// @param stack Guest stack before the callback, with the first argument at the top.
        void DrawItem(bjit::guest::Address item, bjit::guest::Address stack);
        /// Observes a player list through its original draw and publishes whether its items were visible.
        ///
        /// @param frame HUDList::Draw call, identified as the player's by its return address.
        void DrawList(bjit::guest::CallFrame& frame);
        /// Places a batch, sizes the reticle's and adjusts the player's sprite coordinates for the interface
        /// resolution.
        ///
        /// @param frame The game's call with the points and texture coordinates it lends the batch.
        /// @param shape How the batch interprets those points.
        void Batch(bjit::guest::CallFrame& frame, Shape shape);
        /// Forwards the scissor call and records original corners outside a placement adjustment.
        ///
        /// @param frame Draw2D::Clip call with corners in ECX and EAX.
        void SetClip(bjit::guest::CallFrame& frame);
        /// Moves a rectangular scissor when the item anchor changes, retaining the original if scratch allocation
        /// fails.
        ///
        /// @param active Placement used for the pending batch.
        void PlaceClip(const Placement& active);

        TexturedBatch textured;       ///< Optional replacement for the normal textured rectangle path.
        std::function<bool()> hidden; ///< Optional predicate queried for player batches other than the fade.
        /// Whether the item drawn now is the title's fade.
        bool fade = false;
        bool runtimePass = false; ///< Whether the current 2D pass belongs to the runtime.
        /// While the player's HUD draws: whether it drew anything, and whether the title's fade covered it.
        bool rendered = false;
        bool covered = false;                   ///< Whether an opaque enough fade spanned most of the viewport.
        bool panelsReplaced = false;            ///< Whether the title's health and weapon panels are left out.
        std::optional<Panels> panels;           ///< Panels of the last list drawn, until taken.
        std::array<float, 4> fadeColour = {};   ///< The fade over the list being drawn.
        bool reticle = false;                   ///< Whether the item drawn now is the player's reticle at a changed size.
        bool reticleFound = false;              ///< Whether the reticle's code is as DrawItem expects.
        std::atomic<Clock::rep> shownUntil = 0; ///< Monotonic clock count when the player's last visible draw expires.
        Placement placement;                    ///< Anchor, viewport width and sprite sampling density of the current pass.
        /// The player's HUD while its list draws.
        bjit::guest::Address playerList = 0;
        /// Original texture coordinates and positions, stacked for nested batches.
        std::vector<float> saved;
        /// What the game last clipped to, and the anchor its scissor is placed for: negative while it stands as
        /// the game set it.
        ClipCorners clip;
        float clipAnchor = -1.f; ///< Anchor applied to the scissor, negative for the game's original corners.
        /// While the scissor is placed, through the game's Draw2D::Clip.
        bool placingClip = false;
        /// The placed corners, in the game's memory, made as first needed.
        GPointer<ClipCorners> placedClip;
    };
}
