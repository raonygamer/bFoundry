#pragma once

#include <blackout/Export.hpp>

#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/hooks/OwnedHookGroup.hpp>
#include <blackout/ui/FrontEndUpdate.hpp>
#include <blackout/ui/MenuScript.hpp>

#include <blackout/GSymbol.hpp>

#include <string_view>

namespace brunner
{
    class Presentation;
}

namespace blackout::ui
{
    // QUIT on the title menu's pages, after their own buttons: it opens the game's
    // ConfirmWarning page, as the pause menu's QUIT does, and its YES asks bRunner to end
    // the game, its NO goes back. Runs in the front end's update, on the title's thread, once
    // it has read the frame's press and before the page's movie takes it. Placed as it is
    // made, before the title runs, where bRunner can end the game and the game's code is as
    // it expects, and removed as it is destroyed.
    class BLACKOUT_API TitleMenu
    {
    public:
        TitleMenu(bjit::Recompiler& recompiler, const GSymbolTable& symbols, FrontEndUpdate& frontEnd, brunner::Presentation* presentation);

    private:
        // A title page's buttons, as its movie lays them out: QUIT copies the last row, and
        // goes between the last button and the first.
        struct Page
        {
            std::string_view Name;
            std::string_view LastClip;
            std::string_view SourceClip;
            std::string_view FirstButton;
            std::string_view LastButton;
        };

        static const Page Pages[2];

        void update(fixes::layout::FrontEnd& frontEnd);
        // Adds QUIT to page, once, and keeps it under the page's last row.
        void addQuit(const Page& page);
        // ConfirmWarning, opened from page.
        bool confirm(fixes::layout::FrontEnd& frontEnd);
        // Shows the game's string id at binding, one of ConfirmWarning's texts.
        void setText(bjit::Address binding, std::uint32_t id);
        // ConfirmWarning plays the pause menu's sounds, by their numbers there: those the
        // front end plays for the same, while it is shown from a title page.
        std::uint32_t sound(std::uint32_t id) const noexcept;

        brunner::Presentation* m_Presentation;
        MenuScript m_Script;
        GFunction<GPointer<const char>(std::uint32_t)> m_Lookup;
        // The title page ConfirmWarning was opened from, while it is shown.
        const Page* m_Return = nullptr;
        // Whether ConfirmWarning's NO and Back have been sent to it.
        bool m_Routed = false;
        // Last, so that its hooks go first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
