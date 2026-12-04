#include "OptionScenes.hpp"
#include "../animation/PreviewStage.hpp"
#include "../flash/MenuFont.hpp"
#include "FullscreenScenes.hpp"
#include "SharedCategories.hpp"
#include "preview/Preview.hpp"
#include <algorithm>
#include <blackout/InputReservation.hpp>
#include <blackout/MenuNavigation.hpp>
#include <blackout/OptionPreview.hpp>
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/SetupOptions.hpp>
#include <blackout/SharedOptions.hpp>
#include <cstring>
#include <utility>

namespace ui
{
    OptionScenes OptionScenes::s_Instance;

    namespace
    {
        constexpr char s_PictureSetup[] = "PictureSetupXbox";
    }

    bool OptionScenes::publish(const blackout::ModAPI& api)
    {
        s_Instance.m_API = &api;
        static constexpr blackout::NativeOptionsV1 s_LegacyOptions{ [](const char* provider)
        {
            return open(provider, 0);
        } };
        static constexpr blackout::NativeOptions s_Options{ open };
        static constexpr blackout::MenuNavigation s_Navigation{ openFrom };
        static constexpr blackout::NativeSceneProvider s_Provider{ []
        {
            return active() || s_Instance.m_ReturnFocus;
        }, tick };
        static constexpr blackout::InputReservation s_Reservation{ inputReserved };
        return api.publishService(blackout::InputReservationService, &s_Reservation) && api.publishService(blackout::NativeSceneService, &s_Provider) && api.publishService(blackout::NativeOptionsServiceV1, &s_LegacyOptions) && api.publishService(blackout::NativeOptionsService, &s_Options) && api.publishService(blackout::MenuNavigationService, &s_Navigation);
    }

    const blackout::MenuFont* OptionScenes::fontMetrics()
    {
        return &MenuFont::service();
    }

    void OptionScenes::release()
    {
        releaseInput();
        s_Instance.m_API = nullptr;
        PreviewStage::instance().clear();
    }

    bool OptionScenes::inputReserved()
    {
        return s_Instance.m_InputReserved.load();
    }

    void OptionScenes::releaseInput()
    {
        s_Instance.m_InputReserved = false;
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
        if (FullscreenScenes::layout(frame, reveal))
            return true;
        const bool laid = s_Instance.m_List.layout(frame, reveal);
        if (s_Instance.m_Layout && !s_Instance.m_Source.empty())
            PreviewStage::instance().bind(frame, s_Instance.m_Layout->BackdropDepth, s_Instance.m_List.holder(), s_Instance.m_List.values());
        return laid;
    }

    bool OptionScenes::open(const char* provider, std::size_t initialFocus)
    {
        return s_Instance.begin(provider, OptionLayout::Title, nullptr, initialFocus);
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

    bool OptionScenes::begin(const char* provider, const OptionLayout& layout, const char* parent, std::size_t initialFocus)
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
        select({ provider, initialFocus });
        m_BackPage = parent ? parent : screen->BackPage;
        m_BackButton = !parent && screen->BackButton ? screen->BackButton : "";
        m_ReturnFocus = m_Entered = false;
        // Category buttons already target the current retail page. A standalone screen
        // (for example a mission interstitial) needs to request its own transition.
        return parent || request->open(layout.Page);
    }

    void OptionScenes::select(Location location)
    {
        releaseInput();
        m_Source = std::move(location.Service);
        m_Reservation = blackout::InputReservation::serviceName(m_Source.c_str());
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
        bool reserved{};
        const auto result = s_Instance.update(page, script, reserved);
        s_Instance.m_InputReserved = reserved;
        return result;
    }

    const char* OptionScenes::displayScreen()
    {
        blackout::ServiceRef<blackout::SetupCategory> picture(*s_Instance.m_API, blackout::PictureSetupCategory);
        return picture && picture->Screen ? picture->Screen : nullptr;
    }

    bool OptionScenes::previewAllowed(const char* service)
    {
        if (!service || !s_Instance.m_API)
            return false;
        const blackout::ServiceRef<blackout::OptionPreview> page(*s_Instance.m_API, blackout::OptionPreview::serviceName(service).c_str());
        return !page || page->Shown;
    }

    bool OptionScenes::previews(const std::string& source) const
    {
        if (source.empty())
            return false;
        // DISPLAY, GRAPHICS and the pages under them; in the title menu DISPLAY is the game's picture setup, the back page
        // of a page opened from it
        const auto* display = displayScreen();
        const auto root = [&](std::string_view service)
        {
            return service == blackout::GraphicsCategory.Screen || (display && service == display);
        };
        const bool fromPicture = m_Parents.empty() && !_stricmp(m_BackPage.c_str(), s_PictureSetup);
        if (!root(source) && !fromPicture && std::ranges::none_of(m_Parents, [&](const Location& parent)
        {
            return root(parent.Service);
        }))
            return false;
        // a page that asks for no window keeps it closed on the pages under it too
        return previewAllowed(source.c_str()) && std::ranges::all_of(m_Parents, [](const Location& parent)
        {
            return previewAllowed(parent.Service.c_str());
        }) && (!fromPicture || !display || previewAllowed(display));
    }

    blackout::SceneResult OptionScenes::update(const char* page, const blackout::MenuScript& script, bool& reserved)
    {
        using enum blackout::SceneResult;
        if (FullscreenScenes::active())
            return FullscreenScenes::tick(page, script);
        if (!m_Layout || _stricmp(page, m_Layout->Page))
        {
            if (m_Entered || (!m_Source.empty() && _stricmp(page, m_BackPage.c_str())))
            {
                m_Entered = false;
                m_Source.clear();
                m_Pending = {};
                m_Parents.clear();
            }
            if (m_ReturnFocus && !_stricmp(page, m_BackPage.c_str()) && !script.Leaving && !script.RequestedPage)
            {
                auto button = script.member(script.Root, m_BackButton.c_str());
                if (!button)
                {
                    const auto holder = script.member(script.member(script.Root, "Main"), "TextAnim");
                    button = script.member(holder, m_BackButton.c_str());
                }
                if (button && script.member(button, "buttonDown"))
                {
                    script.setFocus(button);
                    m_ReturnFocus = false;
                }
            }
            // the title menu's picture setup asks for the window itself
            if (_stricmp(page, s_PictureSetup))
                PreviewStage::instance().close();
            return Pass;
        }
        // left: the window stays as asked for the page being opened
        if (m_Source.empty())
            return Pass;
        // asked for the page being opened as soon as it is chosen, so the window stays while one GRAPHICS page gives
        // way to another and widens or narrows while the options slide
        PreviewStage::instance().request(previews(m_Pending.Service.empty() ? m_Source : m_Pending.Service));
        if (!m_Pending.Service.empty())
        {
            if (script.RequestedPage && _stricmp(script.RequestedPage, m_Layout->Page))
            {
                m_Pending = {};
                m_Parents.clear();
            }
            else if (script.Leaving || script.RequestedPage)
            {
                m_OutboundMain = 0;
                return Own;
            }
            else if (m_OutboundMain && script.member(script.Root, "Main") == m_OutboundMain)
                return Own;
            else
                select(std::exchange(m_Pending, {}));
        }
        if (script.Leaving || script.RequestedPage)
        {
            if (m_Entered || (script.RequestedPage && _stricmp(script.RequestedPage, m_Layout->Page)))
            {
                // leaving the options pages; the title menu's picture setup keeps the window open
                const char* next = script.RequestedPage ? script.RequestedPage : m_BackPage.c_str();
                const auto* display = displayScreen();
                if (_stricmp(next, s_PictureSetup) || !display || !previewAllowed(display))
                    PreviewStage::instance().close();
                m_Source.clear();
                m_Entered = false;
            }
            return Own;
        }
        m_Entered = true;
        blackout::ServiceRef<blackout::OptionScreen> lease(*m_API, m_Source.c_str());
        const auto* screen = lease ? &*lease : SharedCategories::open(m_Source.c_str());
        if (!screen)
        {
            if (auto request = *retail::MenuRequest::Current)
                request->open(m_BackPage);
            m_Source.clear();
            m_Entered = false;
            return Own;
        }
        if (m_ScreenCount && m_ScreenCount != screen->Count)
        {
            if (auto request = *retail::MenuRequest::Current; request && request->open(m_Layout->Page))
            {
                m_Pending = { m_Source, 0 };
                m_OutboundMain = script.member(script.Root, "Main");
            }
            return Own;
        }
        m_ScreenCount = screen->Count;
        blackout::ServiceRef<blackout::OptionWidgets> widgets(*m_API, m_Widgets.c_str());
        blackout::ServiceRef<blackout::OptionRowCommands> commands(*m_API, m_Commands.c_str());
        blackout::ServiceRef<blackout::OptionLinks> links(*m_API, m_Links.c_str());
        blackout::ServiceRef<blackout::RetailOptionRows> native(*m_API, m_RetailRows.c_str());
        std::size_t selected = screen->Count;
        blackout::ServiceRef<blackout::TextPresentation> captions(*m_API, blackout::TextPresentationService);
        const auto* targets = links ? &*links : SharedCategories::links(*screen);
        blackout::ServiceRef<blackout::MenuGlyphs> glyphs(*m_API, blackout::MenuGlyphsService);
        const bool consumed = m_List.draw(script, *screen, *m_Layout, m_Parents.empty() ? m_BackPage.c_str() : m_Layout->Page, native ? &*native : nullptr, &MenuFont::service(), captions ? &*captions : nullptr, widgets ? &*widgets : nullptr, glyphs ? &*glyphs : nullptr, commands ? &*commands : nullptr, targets, selected);
        if (const blackout::ServiceRef<blackout::InputReservation> capture(*m_API, m_Reservation.c_str()); capture)
            reserved = capture->active();
        blackout::ServiceRef<blackout::OptionActions> actions(*m_API, m_Actions.c_str());
        const bool previewing = previews(m_Source);
        if (!consumed && (previewing || actions || SharedCategories::hasDetails(*screen)))
        {
            const auto focus = m_List.focused(script);
            const auto page = focus ? SharedCategories::details(*screen, *focus) : nullptr;
            const auto result = m_Footer.tick(*m_API, script, actions ? &*actions : nullptr, page != nullptr, previewing);
            if (result == OptionFooter::Result::Invoked)
                return Consume;
            if (result == OptionFooter::Result::NextView)
            {
                preview::Preview::advance();
                return Consume;
            }
            if (result == OptionFooter::Result::Details)
            {
                // no row was confirmed, so the page transition is requested here
                const std::string child = page;
                if (auto request = *retail::MenuRequest::Current; SharedCategories::open(child.c_str(), true) && request && request->open(m_Layout->Page))
                {
                    script.changeSound();
                    m_Parents.push_back({ m_Source, *focus });
                    m_Pending = { child, 0 };
                    m_OutboundMain = script.member(script.Root, "Main");
                    reserved = false;
                }
                return Own;
            }
        }
        if (selected < screen->Count && targets)
        {
            auto child = targets->target(selected);
            if (!child || (!blackout::ServiceRef<blackout::OptionScreen>(*m_API, child) && !SharedCategories::open(child, true)))
                return Consume;
            // Arm the real Flash page action only after its module destination is available.
            const auto focus = script.member(script.member(script.Root, "MyMenu"), "mFocusButton");
            if (!focus || !script.setString(focus, "actionSelectPage", m_Layout->Page) || !script.setMember(focus, "actionSelectFunction", 0))
                return Consume;
            m_Parents.push_back({ m_Source, selected });
            m_Pending = { child, 0 };
        }
        else if (!consumed && script.Input == blackout::menu::Back)
        {
            if (m_Parents.empty())
                m_ReturnFocus = !m_BackButton.empty();
            else
            {
                m_Pending = std::move(m_Parents.back());
                m_Parents.pop_back();
            }
        }
        if (!m_Pending.Service.empty())
        {
            reserved = false;
            m_OutboundMain = script.member(script.Root, "Main");
        }
        return consumed ? Consume : Own;
    }
}
