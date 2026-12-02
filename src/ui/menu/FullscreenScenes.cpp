#include "FullscreenScenes.hpp"
#include <algorithm>
#include <bit>
#include <blackout/MenuAnimationRate.hpp>
#include <blackout/MenuNavigation.hpp>
#include <blackout/MenuSurface.hpp>
#include <blackout/PresentationServices.hpp>
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/ServiceRef.hpp>

namespace ui
{
    using namespace blackout::movie;
    FullscreenScenes FullscreenScenes::s_Instance;

    const blackout::FullscreenPage* FullscreenScenes::page() const
    {
        return static_cast<const blackout::FullscreenPage*>(m_Lease.Interface);
    }

    bool FullscreenScenes::publish(const blackout::ModAPI& api)
    {
        s_Instance.m_API = &api;
        static constexpr blackout::MenuSurface s_Surface{ opacity, legend, active };
        return api.publishService(blackout::MenuSurfaceService, &s_Surface);
    }

    int FullscreenScenes::legend(std::uint32_t clip)
    {
        const auto* page = s_Instance.page();
        return page && s_Instance.m_Main && page->Legend ? page->Legend(clip) : -1;
    }

    bool FullscreenScenes::active()
    {
        return s_Instance.page() != nullptr;
    }

    void FullscreenScenes::release()
    {
        auto& self = s_Instance;
        if (self.m_Lease.Token)
            self.m_API->releaseService(self.m_Lease);
        self.m_Lease = {};
        self.m_Main = self.m_Origin = 0;
    }

    bool FullscreenScenes::open(const char* name, const OptionLayout& layout, const blackout::MenuScript& script)
    {
        auto& self = s_Instance;
        if (active())
            return false;
        self.m_Lease = self.m_API->acquireService(blackout::FullscreenPage::serviceName(name).c_str());
        if (!self.page())
            return false;
        self.m_Origin = script.member(script.Root, "Main");
        self.m_Main = 0;
        self.m_Layout = &layout;
        self.m_Leaving = self.m_Sent = self.m_TransitionObserved = false;
        blackout::ServiceRef<mods::FrontendPresentation> timing(*self.m_API, mods::FrontendService);
        self.m_Animated = !timing || timing->animations();
        blackout::ServiceRef<blackout::MenuAnimationRate> rate(*self.m_API, blackout::MenuAnimationRateService);
        self.m_Rate = rate ? rate->speed() : 1;
        return true;
    }

    float FullscreenScenes::opacity()
    {
        const auto& self = s_Instance;
        if (!active())
            return 1.f;
        if (!self.m_Main)
            return 0.f;
        if (!self.m_Animated)
            return self.m_Leaving ? 0.f : 1.f;
        const auto elapsed = std::chrono::duration<float>(Clock::now() - self.m_Start).count() * self.m_Rate;
        return std::clamp(self.m_Leaving ? self.m_ExitOpacity - elapsed / .16f : elapsed / .2f, 0.f, 1.f);
    }

    blackout::SceneResult FullscreenScenes::tick(const char* pageName, const blackout::MenuScript& script)
    {
        using enum blackout::SceneResult;
        auto& self = s_Instance;
        const auto main = script.member(script.Root, "Main");
        if (_stricmp(pageName, self.m_Layout->Page))
        {
            release();
            return Pass;
        }
        if (script.Leaving || script.RequestedPage)
        {
            self.m_TransitionObserved = true;
            return Own;
        }
        if (!main)
            return Own;
        if (self.m_Sent && (self.m_TransitionObserved || main != self.m_Main))
        {
            release();
            return Pass;
        }
        if (!self.m_Main)
        {
            if (main == self.m_Origin && !self.m_TransitionObserved)
                return Own;
            auto& l = *self.m_Layout;
            if (!self.page()->Build({ l.Page, l.Holder, l.SourceClip, l.FirstButton, l.Anchor, l.BackdropDepth }, script))
                return Own;
            self.m_Main = main;
            self.m_Origin = 0;
            self.m_TransitionObserved = false;
            self.m_Start = Clock::now();
        }
        if (!self.m_Leaving)
        {
            if (self.page()->Input(script))
                return Consume;
            if (script.Input != ::blackout::menu::Back)
                return Own;
            self.m_ExitOpacity = opacity();
            self.m_Start = Clock::now();
            self.m_Leaving = true;
        }
        if (!self.m_Sent && opacity() <= 0.f)
        {
            if (auto request = *retail::MenuRequest::Current)
            {
                script.playBackSound();
                self.m_Sent = request->open(self.m_Layout->Page);
                self.m_TransitionObserved = false;
            }
        }
        return Consume;
    }

    bool FullscreenScenes::layout(const blackout::MenuFrame& frame, RowReveal& reveal)
    {
        if (!active())
            return false;
        auto& self = s_Instance;
        if (frame.Main == self.m_Origin)
            return false;
        if (self.m_Sent && frame.Main != self.m_Main)
            return false;
        ClipHandle main(frame.Main);
        main->Colours[0] = std::bit_cast<std::uint32_t>(self.m_Main == frame.Main ? opacity() : 0.f);
        if (frame.Main != self.m_Main)
            return true;
        blackout::MenuRowLayout rows{};
        self.page()->Layout(frame, rows);
        if (rows.Holder && rows.Rows && rows.Count)
        {
            auto& visible = self.m_Visible;
            visible.clear();
            visible.reserve(rows.Count);
            for (std::size_t i = 0; i < rows.Count; ++i) visible.emplace_back(rows.Rows[i]);
            reveal.update(frame, ClipHandle(rows.Holder), true, visible, rows.FlashDepth, rows.Width, rows.StageSpace, rows.Ordered);
        }
        return true;
    }
}
