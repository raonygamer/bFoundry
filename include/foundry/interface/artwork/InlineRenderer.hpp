#pragma once

#include <foundry/Export.hpp>

#include <foundry/interface/artwork/InlineFont.hpp>

#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace bjit::guest
{
    class CallFrame;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::interface
{
    class HUDPlacement;

    /// The prompts' artwork in the game's own text: a text with the artwork's characters is drawn, or a pickup's
    /// line laid out, with a copy of its font whose glyphs for them sit on a second page; as the text's
    /// rectangles are drawn, those on that page are drawn from the atlas, the rest as the game draws them. The
    /// game's text, and the pickups' lines the HUD keeps, are left as they are. On the title's thread, as the
    /// game draws.
    class FOUNDRY_API InlineRenderer
    {
    public:
        /// Prepares to draw prompts inside text from a shared atlas.
        ///
        /// @param promptAtlas Atlas borrowed while hooks can run.
        explicit InlineRenderer(PromptAtlas& promptAtlas) noexcept :
            atlas(promptAtlas)
        {
        }

        /// Keeps the installed callbacks associated with a single font pool.
        InlineRenderer(const InlineRenderer&) = delete;
        /// Keeps the installed callbacks associated with a single font pool.
        InlineRenderer& operator=(const InlineRenderer&) = delete;

        /// Hooks text and pickup layout and registers a textured rectangle handler.
        ///
        /// @note Install before title startup. Keep the renderer and @p hud alive until hooks stop.
        /// @param hooks Group retaining both entry hooks.
        /// @param hud Placement service used to submit the replacement batches.
        /// @return False on missing drawing functions, missing artwork or mismatched code, leaving text to use
        ///         the game's own glyphs.
        bool Install(HookGroup& hooks, HUDPlacement& hud);

    private:
        /// Substitutes a reusable font copy for an eligible run and falls back to the original call if
        /// preparation fails.
        ///
        /// @param frame Game call whose arguments are borrowed for the duration of the hook.
        /// @param pickup Interpret the stack as a pickup layout call when true, or a text draw otherwise.
        void Text(bjit::guest::CallFrame& frame, bool pickup);
        /// Splits recognized text batches around icon cells, drawing ordinary glyphs with their original texture.
        ///
        /// @param frame Intercepted rectangle call with writable point and UV ranges.
        /// @param draw Synchronous submission of the current subrange through HUD placement.
        /// @return True if replacement drawing handled the batch, false to leave it to the caller.
        bool Rectangles(bjit::guest::CallFrame& frame, const std::function<void()>& draw);

        PromptAtlas& atlas; ///< Shared prompt texture and opaque bounds.
        std::mutex mutex;   ///< Protects checkout and return of unused font copies across drawing threads.
        /// The fonts' copies not in use, kept for the next texts; the game's memory they take is kept for the
        /// process, as the game may still draw from it.
        std::vector<std::unique_ptr<InlineFont>> fonts;
    };
}
