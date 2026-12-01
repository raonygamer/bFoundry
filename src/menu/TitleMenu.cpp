#include "TitleMenu.hpp"
#include "game/layouts/GameState.hpp"
#include <cstring>

namespace presentation
{
    const TitleMenu::Buttons* TitleMenu::s_Return;
    bool TitleMenu::s_Confirmed;
    const blackout::ModAPI* TitleMenu::s_API;
    blackout::ServiceLease TitleMenu::s_Controls;

    bool TitleMenu::publish(const blackout::ModAPI& api)
    {
        if (!blackout::BindGuestMemory(api))
            return false;
        s_API = &api;
        s_Controls = api.acquireService(blackout::MenuControlsService);
        if (!s_Controls.Interface)
            return false;
        static constexpr Buttons profile{ "blacktitlemenu", "operatorprofile_text", "_level4.Main.TextAnim.operatorprofile_text", "continueButton", "profileButton" };
        static constexpr Buttons start{ "blacktitlemenu2", "options_text", "_level4.Main.TextAnim.options_text", "startButton", "optionsButton" };
        static constexpr blackout::MenuPage profilePage{ [](const blackout::MenuScript& script)
        {
            return update(script, profile);
        }, nullptr };
        static constexpr blackout::MenuPage startPage{ [](const blackout::MenuScript& script)
        {
            return update(script, start);
        }, nullptr };
        static constexpr blackout::MenuPage confirmPage{ confirm, sound };
        return api.publishService("menu.page.2.blacktitlemenu", &profilePage) &&
               api.publishService("menu.page.2.blacktitlemenu2", &startPage) &&
               api.publishService("menu.page.2.confirmwarning", &confirmPage);
    }

    bool TitleMenu::update(const blackout::MenuScript& script, const Buttons& buttons)
    {
        // The page request clears before the outgoing title timeline finishes.
        // Keep the originating title until its confirmation has been handled.
        s_Confirmed = false;
        auto holder = script.member(script.member(script.Root, "Main"), "TextAnim");
        static constexpr blackout::MenuButton quit{ "QuitButton", "100", "$FE_QUIT", "ConfirmWarning", 25.f };
        const auto& controls = *static_cast<const blackout::MenuControls*>(s_Controls.Interface);
        const auto menu = script.member(script.Root, "MyMenu");
        if (menu && controls.appendButton(script, { holder, buttons.LastClip, buttons.SourcePath, buttons.First, buttons.Last }, quit) == blackout::ButtonState::Created)
            script.setString(menu, "mstrPageBack", quit.TargetPage);
        if (script.RequestedPage && !_stricmp(script.RequestedPage, "ConfirmWarning"))
        {
            // SetupConfirmWarning's title and body bindings in the retail US image.
            constexpr std::uint32_t titleBinding = 0x2EC600, bodyBinding = 0x2EC8F8;
            script.setLocalizedText(titleBinding, 0x4A8272D7);
            script.setLocalizedText(bodyBinding, 0x50756353);
            s_Return = &buttons;
        }
        return false;
    }

    void TitleMenu::release()
    {
        if (s_Controls.Token)
            s_API->releaseService(s_Controls);
        s_Controls = {};
        s_API = nullptr;
        s_Return = nullptr;
        s_Confirmed = false;
    }

    bool TitleMenu::confirm(const blackout::MenuScript& script)
    {
        auto game = *retail::Game::Current;
        if (!s_Return || !game || !game->inFrontend())
            return false;
        auto menu = script.member(script.Root, "MyMenu");
        auto no = script.member(script.Root, "noButton");
        if (menu && no && !s_Confirmed)
            s_Confirmed = script.setString(no, "actionSelectPage", s_Return->Page) && script.setString(menu, "mstrPageBack", s_Return->Page);
        if (!script.ConfirmPressed || script.RequestedPage || script.Leaving)
            return false;
        auto yes = script.member(script.Root, "yesButton");
        if (!yes || script.member(menu, "mFocusButton") != yes)
            return false;
        script.requestExit();
        s_Return = nullptr;
        return true;
    }

    std::uint32_t TitleMenu::sound(std::uint32_t id)
    {
        auto game = *retail::Game::Current;
        // ConfirmWarning uses the pause bank. Translate its six sounds for the frontend instance.
        constexpr std::uint32_t sounds[]{ 8, 6, 7, 10, 5, 4 };
        return s_Return && game && game->inFrontend() && id >= 1 && id <= std::size(sounds) ? sounds[id - 1] : id;
    }
}
