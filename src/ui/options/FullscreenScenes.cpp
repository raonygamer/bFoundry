#include <blackout/ui/options/FullscreenScenes.hpp>

#include <blackout/apt/AptValue.hpp>
#include <blackout/ui/MenuScript.hpp>
#include <blackout/ui/animation/MenuAnimation.hpp>
#include <blackout/ui/options/OptionLayout.hpp>

#include <algorithm>
#include <bit>

namespace blackout::ui::options
{
    namespace
    {
        namespace layout = fixes::layout;

        // How long the scene fades in and out at the menus' first speed.
        constexpr float FadeIn = .2f;
        constexpr float FadeOut = .16f;
    }

    bool FullscreenScenes::open(FullscreenScene& scene, const OptionLayout& layout)
    {
        if (active())
        {
            return false;
        }
        m_Scene = &scene;
        m_Origin = MenuScript::clip(MenuScript::root().as<apt::Value>(), "Main");
        m_Main = nullptr;
        m_Layout = &layout;
        m_Leaving = m_Sent = m_TransitionObserved = false;
        m_Animated = !m_Animations || m_Animations();
        m_Rate = m_Speed ? std::max(m_Speed(), 1) : 1;
        return true;
    }

    void FullscreenScenes::release() noexcept
    {
        m_Scene = nullptr;
        m_Main = m_Origin = nullptr;
    }

    float FullscreenScenes::opacity() const
    {
        if (!active())
        {
            return 1.f;
        }
        if (!m_Main)
        {
            return 0.f;
        }
        if (!m_Animated)
        {
            return m_Leaving ? 0.f : 1.f;
        }
        const float elapsed = std::chrono::duration<float>(Clock::now() - m_Start).count() * static_cast<float>(m_Rate);
        return std::clamp(m_Leaving ? m_ExitOpacity - elapsed / FadeOut : elapsed / FadeIn, 0.f, 1.f);
    }

    FullscreenScenes::Result FullscreenScenes::tick(layout::FrontEnd& frontEnd, MenuScript& script, layout::MenuInput input)
    {
        if (!active())
        {
            return Result::Pass;
        }
        const GPointer<apt::CIH> main = MenuScript::clip(MenuScript::root().as<apt::Value>(), "Main");
        if (!apt::sameName(frontEnd.page(), m_Layout->Page))
        {
            release();
            return Result::Pass;
        }
        if (frontEnd.Leaving != 0 || !frontEnd.requested().empty())
        {
            m_TransitionObserved = true;
            return Result::Own;
        }
        if (!main)
        {
            return Result::Own;
        }
        if (m_Sent && (m_TransitionObserved || main != m_Main))
        {
            // Loaded again without the scene.
            release();
            return Result::Pass;
        }
        if (!m_Main)
        {
            // Until the page has loaded again for the scene.
            if (main == m_Origin && !m_TransitionObserved)
            {
                return Result::Own;
            }
            const OptionLayout& page = *m_Layout;
            if (!m_Scene->build({ page.Page, page.Holder, page.SourceClip, page.FirstButton, page.Anchor, page.BackdropDepth }, script))
            {
                return Result::Own;
            }
            m_Main = main;
            m_Origin = nullptr;
            m_TransitionObserved = false;
            m_Start = Clock::now();
        }
        if (!m_Leaving)
        {
            if (m_Scene->input(script, input))
            {
                return Result::Consume;
            }
            if (input != layout::MenuInput::Back)
            {
                return Result::Own;
            }
            m_ExitOpacity = opacity();
            m_Start = Clock::now();
            m_Leaving = true;
        }
        if (!m_Sent && opacity() <= 0.f)
        {
            script.playBack();
            m_Sent = frontEnd.open(m_Layout->Page);
            m_TransitionObserved = false;
        }
        return Result::Consume;
    }

    bool FullscreenScenes::layout(const animation::MenuFrame& frame, animation::MenuAnimation& animation, bool animated)
    {
        // Once the page is asked for again, its new load may take the scene's place in memory:
        // it is not the scene's, however it compares.
        if (!active() || frame.Main == m_Origin || (m_Sent && (m_TransitionObserved || frame.Main != m_Main)))
        {
            return false;
        }
        frame.Main->CXForm.Words[0] = std::bit_cast<std::uint32_t>(m_Main == frame.Main ? opacity() : 0.f);
        if (frame.Main != m_Main)
        {
            return true;
        }
        SceneRows rows;
        m_Scene->layout(frame, rows);
        if (rows.Holder && !rows.Rows.empty())
        {
            animation.reveal(frame, rows.Holder, rows.Rows, animated, rows.Style);
        }
        return true;
    }
}
