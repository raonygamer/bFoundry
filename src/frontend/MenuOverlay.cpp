#include "MenuOverlay.hpp"
#include "settings/InterfaceSettings.hpp"
#include <atomic>
#include <blackout/NativeUI.hpp>
#include <cstdio>
#include <cstring>
#include <limits>
namespace presentation
{
    namespace
    {
        enum class Title
        {
            None,
            Profile,
            Start
        };
        struct Anchor
        {
            Title Page;
            float Slide;
        };
        std::atomic<Anchor> s_Anchor{};
        Title titlePage(const char* page)
        {
            if (!_stricmp(page, "BlackTitleMenu"))
                return Title::Profile;
            if (!_stricmp(page, "BlackTitleMenu2"))
                return Title::Start;
            return Title::None;
        }
    }
    const blackout::ModAPI* MenuOverlay::s_API;
    blackout::ServiceLease MenuOverlay::s_Clips;

    void MenuOverlay::sample(const char* page, std::uint32_t root)
    {
        const Title title = titlePage(page);
        Anchor anchor{};
        if (root && title != Title::None)
        {
            auto& clips = *static_cast<const blackout::NativeUI*>(s_Clips.Interface);
            struct Legend
            {
                const blackout::NativeUI& Clips;
                float X;
                float Y;
                bool Found;
            };
            Legend confirm{ clips, 0, std::numeric_limits<float>::lowest(), false };
            // The lowest authored prompt with both a Button and a Text child confirms.
            clips.visitChildren(clips.findChild(root, "Main"), &confirm, [](void* data, std::uint32_t clip, const char*, const blackout::ClipTransform& transform)
            {
                auto& legend = *static_cast<Legend*>(data);
                if (transform.Y > legend.Y && legend.Clips.findChild(clip, "Button") && legend.Clips.findChild(clip, "Text"))
                {
                    legend.X = transform.X;
                    legend.Y = transform.Y;
                    legend.Found = true;
                }
                return true;
            });
            if (confirm.Found)
            {
                // Rest positions on frame 29 of the two retail title movies.
                const float rest = title == Title::Start ? -44.f : -53.5f;
                anchor = { title, confirm.X - rest };
            }
        }
        s_Anchor.store(anchor, std::memory_order_relaxed);
    }

    bool MenuOverlay::visible(const char* page)
    {
        const auto anchor = s_Anchor.load(std::memory_order_relaxed);
        return InterfaceSettings::fpsCounter() || (anchor.Page != Title::None && anchor.Page == titlePage(page));
    }
    void MenuOverlay::draw(const blackout::CaptionCanvas& canvas, float fps, const char* page)
    {
        constexpr float ink = 186 / 255.f, size = 15;
        if (InterfaceSettings::fpsCounter())
        {
            char text[32];
            std::snprintf(text, sizeof(text), "FPS: %.1f", static_cast<double>(fps));
            canvas.text(text, 8, 8, size, ink, 1);
        }
        const auto anchor = s_Anchor.load(std::memory_order_relaxed);
        if (anchor.Page != Title::None && anchor.Page == titlePage(page))
        {
            constexpr const char* lines[] = { "XBERv3", "BLACKOUT" };
            const float right = canvas.Width - 80 + anchor.Slide;
            float y = 427;
            for (const char* line : lines)
            {
                canvas.plainText(line, right - canvas.measure(line, size), y, size, ink, 1);
                y += size;
            }
        }
    }
    bool MenuOverlay::publish(const blackout::ModAPI& api)
    {
        s_API = &api;
        s_Clips = api.acquireService(blackout::NativeUIService);
        static constexpr blackout::MenuOverlay s_Overlay{ sample, visible, draw };
        return s_Clips.Interface && api.publishService(blackout::MenuOverlayService, &s_Overlay);
    }
    void MenuOverlay::release()
    {
        if (s_Clips.Token)
            s_API->releaseService(s_Clips);
        s_Clips = {};
        s_API = nullptr;
        s_Anchor.store({}, std::memory_order_relaxed);
    }
}
