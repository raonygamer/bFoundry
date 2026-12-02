#include "OptionScenes.hpp"
#include "../flash/MenuFont.hpp"
#include "FullscreenScenes.hpp"
#include "SharedCategories.hpp"
#include <blackout/MenuNavigation.hpp>
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/ServiceRef.hpp>
#include <cstring>
#include <utility>

namespace ui
{
    OptionScenes OptionScenes::s_Instance;

    bool OptionScenes::publish(const blackout::ModAPI& api)
    {
        s_Instance.m_API = &api;
        s_Instance.m_Glyphs = api.acquireService(blackout::MenuGlyphsService);
        static constexpr blackout::NativeOptions s_Options{ open };
        static constexpr blackout::MenuNavigation s_Navigation{ openFrom };
        static constexpr blackout::NativeSceneProvider s_Provider{ []
        {
            return active() || s_Instance.m_ReturnFocus;
        }, tick };
        return api.publishService(blackout::NativeSceneService, &s_Provider) && api.publishService(blackout::NativeOptionsService, &s_Options) && api.publishService(blackout::MenuNavigationService, &s_Navigation);
    }

    const blackout::MenuFont* OptionScenes::fontMetrics()
    {
        return &MenuFont::service();
    }

    void OptionScenes::release()
    {
        if (s_Instance.m_Glyphs.Token)
            s_Instance.m_API->releaseService(s_Instance.m_Glyphs);
        s_Instance.m_Glyphs = {};
    }

    bool OptionScenes::active()
    {
        return FullscreenScenes::active() || !s_Instance.m_Source.empty();
    }

    void OptionScenes::commit(const blackout::MenuFrame& frame)
    {
        s_Instance.m_List.commit(frame);
    }

    bool OptionScenes::layout(const blackout::MenuFrame& frame, RowReveal& reveal)
    {
        return FullscreenScenes::layout(frame, reveal) || s_Instance.m_List.layout(frame, reveal);
    }

    bool OptionScenes::open(const char* provider)
    {
        return s_Instance.begin(provider, OptionLayout::Title, nullptr);
    }

    bool OptionScenes::openSetup(const char* provider, const char* parent, const char* button)
    {
        if (!s_Instance.begin(provider, OptionLayout::Title, parent))
            return false;
        s_Instance.m_BackButton = button;
        return true;
    }

    bool OptionScenes::openFrom(const char* provider, const char* parent)
    {
        auto layout = OptionLayout::find(parent);
        return layout && s_Instance.begin(provider, *layout, parent);
    }

    bool OptionScenes::begin(const char* provider, const OptionLayout& layout, const char* parent)
    {
        auto request = *retail::MenuRequest::Current;
        if (!request || !provider || !m_Source.empty())
            return false;
        blackout::ServiceRef<blackout::OptionScreen> lease(*m_API, provider);
        const auto* screen = lease ? &*lease : SharedCategories::open(provider, true);
        if (!screen || !screen->Count || !screen->Row || !screen->Activate || !screen->Title || (!parent && !screen->BackPage))
            return false;
        m_Parents.clear();
        m_Pending = {};
        m_OutboundMain = 0;
        m_Layout = &layout;
        select({ provider, 0 });
        m_BackPage = parent ? parent : screen->BackPage;
        m_BackButton = !parent && screen->BackButton ? screen->BackButton : "";
        m_ReturnFocus = m_Entered = false;
        // Category buttons already target the current retail page. A standalone screen
        // (for example a mission interstitial) needs to request its own transition.
        return parent || request->open(layout.Page);
    }

    void OptionScenes::select(Location location)
    {
        m_Source = std::move(location.Service);
        m_RetailRows = blackout::RetailOptionRows::serviceName(m_Layout->Page, m_Source.c_str());
        m_Widgets = blackout::OptionWidgets::serviceName(m_Source.c_str());
        m_Commands = blackout::OptionRowCommands::serviceName(m_Source.c_str());
        m_Links = blackout::OptionLinks::serviceName(m_Source.c_str());
        m_ScreenCount = 0;
        m_List = {};
        m_Footer = {};
        m_Actions = blackout::OptionActions::serviceName(m_Source.c_str());
        m_List.restoreFocus(location.Focus);
        m_Entered = false;
    }

    blackout::SceneResult OptionScenes::tick(const char* page, const blackout::MenuScript& script)
    {
        using enum blackout::SceneResult;
        if (FullscreenScenes::active())
            return FullscreenScenes::tick(page, script);
        auto& self = s_Instance;
        if (!self.m_Layout || _stricmp(page, self.m_Layout->Page))
        {
            if (self.m_Entered || (!self.m_Source.empty() && _stricmp(page, self.m_BackPage.c_str())))
            {
                self.m_Entered = false;
                self.m_Source.clear();
                self.m_Pending = {};
                self.m_Parents.clear();
            }
            if (self.m_ReturnFocus && !_stricmp(page, self.m_BackPage.c_str()) && !script.Leaving && !script.RequestedPage)
            {
                auto button = script.member(script.Root, self.m_BackButton.c_str());
                if (!button)
                {
                    const auto holder = script.member(script.member(script.Root, "Main"), "TextAnim");
                    button = script.member(holder, self.m_BackButton.c_str());
                }
                if (button && script.member(button, "buttonDown"))
                {
                    script.setFocus(button);
                    self.m_ReturnFocus = false;
                }
            }
            return Pass;
        }
        if (self.m_Source.empty())
            return Pass;
        if (!self.m_Pending.Service.empty())
        {
            if (script.RequestedPage && _stricmp(script.RequestedPage, self.m_Layout->Page))
            {
                self.m_Pending = {};
                self.m_Parents.clear();
            }
            else if (script.Leaving || script.RequestedPage)
            {
                self.m_OutboundMain = 0;
                return Own;
            }
            else if (self.m_OutboundMain && script.member(script.Root, "Main") == self.m_OutboundMain)
                return Own;
            else
                self.select(std::exchange(self.m_Pending, {}));
        }
        if (script.Leaving || script.RequestedPage)
        {
            if (self.m_Entered || (script.RequestedPage && _stricmp(script.RequestedPage, self.m_Layout->Page)))
            {
                self.m_Source.clear();
                self.m_Entered = false;
            }
            return Own;
        }
        self.m_Entered = true;
        blackout::ServiceRef<blackout::OptionScreen> lease(*self.m_API, self.m_Source.c_str());
        const auto* screen = lease ? &*lease : SharedCategories::open(self.m_Source.c_str());
        if (!screen)
        {
            if (auto request = *retail::MenuRequest::Current)
                request->open(self.m_BackPage);
            self.m_Source.clear();
            self.m_Entered = false;
            return Own;
        }
        if (self.m_ScreenCount && self.m_ScreenCount != screen->Count)
        {
            if (auto request = *retail::MenuRequest::Current; request && request->open(self.m_Layout->Page))
            {
                self.m_Pending = { self.m_Source, 0 };
                self.m_OutboundMain = script.member(script.Root, "Main");
            }
            return Own;
        }
        self.m_ScreenCount = screen->Count;
        blackout::ServiceRef<blackout::OptionWidgets> widgets(*self.m_API, self.m_Widgets.c_str());
        blackout::ServiceRef<blackout::OptionRowCommands> commands(*self.m_API, self.m_Commands.c_str());
        blackout::ServiceRef<blackout::OptionLinks> links(*self.m_API, self.m_Links.c_str());
        blackout::ServiceRef<blackout::RetailOptionRows> native(*self.m_API, self.m_RetailRows.c_str());
        std::size_t selected = screen->Count;
        blackout::ServiceRef<blackout::TextPresentation> captions(*self.m_API, blackout::TextPresentationService);
        const auto* targets = links ? &*links : SharedCategories::links(*screen);
        const bool consumed = self.m_List.draw(script, *screen, *self.m_Layout, self.m_Parents.empty() ? self.m_BackPage.c_str() : self.m_Layout->Page, native ? &*native : nullptr, &MenuFont::service(), captions ? &*captions : nullptr, widgets ? &*widgets : nullptr, static_cast<const blackout::MenuGlyphs*>(self.m_Glyphs.Interface), commands ? &*commands : nullptr, targets, selected);
        blackout::ServiceRef<blackout::OptionActions> actions(*self.m_API, self.m_Actions.c_str());
        if (!consumed && actions && self.m_Footer.tick(*self.m_API, script, *actions))
            return Consume;
        if (selected < screen->Count && targets)
        {
            auto child = targets->target(selected);
            if (!child || (!blackout::ServiceRef<blackout::OptionScreen>(*self.m_API, child) && !SharedCategories::open(child, true)))
                return Consume;
            // Arm the real Flash page action only after its module destination is available.
            const auto focus = script.member(script.member(script.Root, "MyMenu"), "mFocusButton");
            if (!focus || !script.setString(focus, "actionSelectPage", self.m_Layout->Page) || !script.setMember(focus, "actionSelectFunction", 0))
                return Consume;
            self.m_Parents.push_back({ self.m_Source, selected });
            self.m_Pending = { child, 0 };
        }
        else if (!consumed && script.Input == blackout::menu::Back)
        {
            if (self.m_Parents.empty())
                self.m_ReturnFocus = !self.m_BackButton.empty();
            else
            {
                self.m_Pending = std::move(self.m_Parents.back());
                self.m_Parents.pop_back();
            }
        }
        if (!self.m_Pending.Service.empty())
            self.m_OutboundMain = script.member(script.Root, "Main");
        return consumed ? Consume : Own;
    }
}
