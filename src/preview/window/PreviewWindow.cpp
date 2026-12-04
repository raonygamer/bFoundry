#include "PreviewWindow.hpp"
#include <algorithm>
#include <blackout/RasterSampling.hpp>
#include <blackout/ServiceRef.hpp>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>

namespace preview
{
    namespace
    {
        // the first view appears, and one view gives way to the next, over these
        constexpr float s_AppearSeconds = 0.3f, s_FadeSeconds = 0.25f;
        // the view after the viewpoints: what the game itself draws behind the window
        constexpr std::size_t s_World = std::size(s_Viewpoints);
        // a menu that stops asking has gone
        constexpr auto s_Silence = std::chrono::milliseconds(300);
        // the view drifts this far to either side, over this long
        constexpr float s_Drift = 4 * s_Degree, s_DriftSeconds = 24;
    }

    PreviewWindow::PreviewWindow(const blackout::ModAPI& api) :
        m_API(api),
        m_Loader(api)
    {
    }

    void PreviewWindow::request(const Opening& opening)
    {
        const std::lock_guard lock(m_Mutex);
        m_Opening = opening;
        m_Asked = Clock::now();
    }

    void PreviewWindow::advance()
    {
        ++m_Advances;
    }

    void PreviewWindow::stop()
    {
        request({});
        m_Loader.stop();
    }

    void PreviewWindow::record(const blackout::OutputFrame& frame)
    {
        const auto now = Clock::now();
        const float seconds = std::min(std::chrono::duration<float>(now - m_Last).count(), 0.1f);
        m_Last = now;
        Opening opening{};
        {
            const std::lock_guard lock(m_Mutex);
            if (now - m_Asked < s_Silence)
                opening = m_Opening;
        }
        if (!(opening.Open > 0))
        {
            // the scene and the images are only held while the window is there
            if (m_Shown || m_Requested)
            {
                m_Renderer.release(frame);
                m_Shown.reset();
                m_Requested.reset();
                m_Ready.reset();
                m_Loader.take();
            }
            m_Appeared = 0;
            m_Open = false;
            return;
        }
        // a window over the world opens on it; elsewhere it returns to the view last shown
        if (!std::exchange(m_Open, true))
        {
            if (opening.WorldBehind)
                m_View = s_World;
            else if (m_View == s_World)
                m_View = 0;
        }
        follow(frame, opening.WorldBehind, seconds);
        if (!m_Shown)
            return;
        const auto across = [&](float fraction)
        {
            return std::int32_t(std::lround(frame.ViewLeft + fraction * frame.ViewWidth));
        };
        const auto top = std::int32_t(std::lround(frame.ViewTop)), bottom = std::int32_t(std::lround(frame.ViewTop + frame.ViewHeight));
        const Area clip{ across(opening.Left), top, across(opening.Right), bottom };
        if (*m_Shown == s_World)
        {
            // the world is in the frame already, and only has to come up from the dark
            m_Appeared = 1;
            m_Renderer.cover(frame, clip, opening.Open * (1 - m_Brightness));
            return;
        }
        m_Appeared = std::min(m_Appeared + seconds / s_AppearSeconds, 1.f);
        auto camera = s_Viewpoints[*m_Shown].View;
        const float turn = std::fmod(std::chrono::duration<float>(now.time_since_epoch()).count(), s_DriftSeconds) / s_DriftSeconds;
        camera.Yaw += s_Drift * std::sin(turn * 6.28318531f);
        // drawn at the open window's size, so its images last while the curtains travel, and shown between them
        m_Renderer.draw(frame, camera, quality(), { across(opening.FullLeft), top, across(opening.FullRight), bottom }, clip, opening.Open * m_Appeared, m_Brightness);
    }

    void PreviewWindow::follow(const blackout::OutputFrame& frame, bool worldBehind, float seconds)
    {
        if (const auto advances = m_Advances.load(); advances != m_Seen)
        {
            m_View = (m_View + (advances - m_Seen)) % (std::size(s_Viewpoints) + (worldBehind ? 1 : 0));
            m_Seen = advances;
        }
        // the view on screen goes dark while the next one is read, and the next comes up from the dark
        const bool leaving = m_Shown && *m_Shown != m_View;
        m_Brightness = std::clamp(m_Brightness + (leaving ? -seconds : seconds) / s_FadeSeconds, 0.f, 1.f);
        if (m_View == s_World)
        {
            m_Ready.reset();
            m_Loader.take();
            m_Requested.reset();
            if (m_Shown != m_View && (!leaving || m_Brightness <= 0))
            {
                // the world needs nothing read, and the first view nothing to come up from
                m_Brightness = m_Shown ? 0.f : 1.f;
                m_Renderer.release(frame);
                m_Shown = m_View;
            }
            return;
        }
        if (m_Requested != m_View && m_Shown != m_View)
        {
            m_Loader.request(m_View);
            m_Requested = m_View;
        }
        if (auto loaded = m_Loader.take(); loaded && loaded->View == m_View)
            m_Ready = std::move(loaded);
        if (!m_Ready || (leaving && m_Brightness > 0))
            return;
        if (m_Ready->View == m_View)
        {
            if (m_Ready->Scene && m_Renderer.show(frame, *m_Ready->Scene))
            {
                // the first view has nothing to come up from
                m_Brightness = m_Shown ? 0.f : 1.f;
                m_Shown = m_Ready->View;
            }
            else
            {
                m_API.log(("Preview: view " + std::to_string(m_Ready->View) + " could not be shown").c_str());
                // the view on screen stays, and is the one shown again
                if (m_Shown)
                    m_View = *m_Shown;
            }
        }
        m_Ready.reset();
    }

    Quality PreviewWindow::quality() const
    {
        // what the world itself is drawn with, so the window answers to the settings beside it
        Quality result{ 1, 1 };
        if (blackout::ServiceRef<blackout::RasterSampling> sampling(m_API, blackout::RasterSamplingService); sampling)
        {
            result.Samples = std::max(sampling->sceneSamples(), 1u);
            result.Anisotropy = sampling->anisotropy({ true, true, false, 8 }, 1);
        }
        return result;
    }
}
