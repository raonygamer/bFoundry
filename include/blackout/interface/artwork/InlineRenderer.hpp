#pragma once

#include <blackout/Export.hpp>

#include <blackout/interface/artwork/InlineFont.hpp>

#include <blackout/GSymbol.hpp>

#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace bjit
{
    class CallFrame;
}

namespace blackout
{
    class HookGroup;
}

namespace blackout::interface
{
    class HUDPlacement;

    // The prompts' artwork in the game's own text: a text with the artwork's characters is
    // drawn, or a pickup's line laid out, with a copy of its font whose glyphs for them sit
    // on a second page; as the text's rectangles are drawn, those on that page are drawn
    // from the atlas, the rest as the game draws them. The game's text, and the pickups'
    // lines the HUD keeps, are left as they are. On the title's thread, as the game draws.
    class BLACKOUT_API InlineRenderer
    {
    public:
        explicit InlineRenderer(PromptAtlas& atlas) noexcept :
            m_Atlas(atlas)
        {
        }

        InlineRenderer(const InlineRenderer&) = delete;
        InlineRenderer& operator=(const InlineRenderer&) = delete;

        // Hooks the game's text and pickups' layout, and draws the artwork through hud's
        // batch of textured rectangles, before the title runs: false where the game's code
        // is not as expected, when text shows the artwork's characters as the font has them.
        bool install(HookGroup& hooks, const GSymbolTable& symbols, HUDPlacement& hud);

    private:
        void text(bjit::CallFrame& frame, bool pickup);
        bool rectangles(bjit::CallFrame& frame, const std::function<void()>& draw);

        PromptAtlas& m_Atlas;
        std::mutex m_Mutex;
        // The fonts' copies not in use, kept for the next texts; the game's memory they take
        // is kept for the process, as the game may still draw from it.
        std::vector<std::unique_ptr<InlineFont>> m_Fonts;
        // While a text with the artwork draws.
        bool m_Inline = false;
        // Since a pickup's line with the artwork was laid out, until the next is.
        bool m_Pickup = false;
    };
}
