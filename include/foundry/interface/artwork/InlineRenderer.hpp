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

    // The prompts' artwork in the game's own text: a text with the artwork's characters is
    // drawn, or a pickup's line laid out, with a copy of its font whose glyphs for them sit
    // on a second page; as the text's rectangles are drawn, those on that page are drawn
    // from the atlas, the rest as the game draws them. The game's text, and the pickups'
    // lines the HUD keeps, are left as they are. On the title's thread, as the game draws.
    class FOUNDRY_API InlineRenderer
    {
    public:
        explicit InlineRenderer(PromptAtlas& promptAtlas) noexcept :
            atlas(promptAtlas)
        {
        }

        InlineRenderer(const InlineRenderer&) = delete;
        InlineRenderer& operator=(const InlineRenderer&) = delete;

        // Hooks the game's text and pickups' layout, and draws the artwork through hud's
        // batch of textured rectangles, before the title runs: false where the game's code
        // is not as expected, when text shows the artwork's characters as the font has them.
        bool Install(HookGroup& hooks, HUDPlacement& hud);

    private:
        void Text(bjit::guest::CallFrame& frame, bool pickup);
        bool Rectangles(bjit::guest::CallFrame& frame, const std::function<void()>& draw);

        PromptAtlas& atlas;
        std::mutex mutex;
        // The fonts' copies not in use, kept for the next texts; the game's memory they take
        // is kept for the process, as the game may still draw from it.
        std::vector<std::unique_ptr<InlineFont>> fonts;
    };
}
