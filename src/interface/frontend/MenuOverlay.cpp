#include "MenuOverlay.hpp"
#include "interface/settings/InterfaceSettings.hpp"
#include "ui/flash/FlashService.hpp"
#include <atomic>
#include <blackout/FlashClip.hpp>
#include <blackout/NativeUI.hpp>
#include <blackout/Presentation.hpp>
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/ServiceRef.hpp>
#include <cstdio>
#include <cstring>
#include <limits>
#include <optional>
#include <utility>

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
        // the page's movie drew the counter this frame; guest thread
        bool s_CounterInPage{};
        std::optional<blackout::ServiceRef<blackout::PresentationTiming>> s_Timing;

        const char* currentPage()
        {
            const auto ui = *retail::MenuRequest::Current;
            return ui ? ui->Page : "";
        }

        void counter(const blackout::HUDCanvas& canvas, float fps)
        {
            char text[32];
            std::snprintf(text, sizeof(text), "FPS: %.1f", static_cast<double>(fps));
            canvas.text(text, 8, 8, 15, 186 / 255.f, 1);
        }

        Title titlePage(const char* page)
        {
            if (!_stricmp(page, "BlackTitleMenu"))
                return Title::Profile;
            if (!_stricmp(page, "BlackTitleMenu2"))
                return Title::Start;
            return Title::None;
        }
    }

    void MenuOverlay::onMovieDraw(std::uint32_t root)
    {
        using namespace blackout::movie;
        if (!s_Timing || !*s_Timing)
            return;
        constexpr int menuLevel = 4;
        ClipHandle movie(root);
        sample(currentPage(), clipType(movie) == MovieType && depth(movie) == menuLevel ? root : 0);
    }

    void MenuOverlay::sample(const char* page, std::uint32_t root)
    {
        const Title title = titlePage(page);
        Anchor anchor{};
        if (root && title != Title::None)
        {
            auto& clips = ui::FlashService::service();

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

    void MenuOverlay::drawInPage(const blackout::HUDCanvas& canvas)
    {
        if (!s_Timing || !*s_Timing || !InterfaceSettings::fpsCounter())
            return;
        counter(canvas, (*s_Timing)->frameRate());
        s_CounterInPage = true;
    }

    void MenuOverlay::draw(const blackout::HUDCanvas& canvas, float fps, const char* page)
    {
        if (InterfaceSettings::fpsCounter())
            counter(canvas, fps);
        drawTitle(canvas, page);
    }

    void MenuOverlay::drawTitle(const blackout::HUDCanvas& canvas, const char* page)
    {
        constexpr float ink = 186 / 255.f, size = 15;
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
        static constexpr blackout::MenuOverlay s_Overlay{ sample, visible, draw };
        if (!api.publishService(blackout::MenuOverlayService, &s_Overlay))
            return false;
        s_Timing.emplace(api, blackout::PresentationTimingService);
        if (!*s_Timing)
            return true;
        static constexpr blackout::HUDLayer s_Layer{ []
        {
            return visible(currentPage());
        }, [](const blackout::HUDCanvas& canvas)
        {
            // the pause menu shows no HUD layer, so a page's movie draws the counter itself
            if (std::exchange(s_CounterInPage, false))
                drawTitle(canvas, currentPage());
            else
                draw(canvas, (*s_Timing)->frameRate(), currentPage());
        } };
        return api.publishService("hud.layer.blackout-runtime.frontend", &s_Layer);
    }

    void MenuOverlay::release()
    {
        s_Anchor.store({}, std::memory_order_relaxed);
        s_Timing.reset();
    }
}
