#include "ControlSurface.hpp"
#include "ControlHUD.hpp"
#include "GameCanvas.hpp"
#include "HUDPlacement.hpp"
#include "i18n/catalog/Captions.hpp"
#include "input/controls/Bindings.hpp"
#include "input/dualsense/AdaptiveTriggers.hpp"
#include "input/keyboard/KeyboardMapping.hpp"
#include "interface/prompts/ControllerArtwork.hpp"
#include <blackout/Context.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/ServiceRef.hpp>
#include <chrono>
#include <optional>

namespace presentation
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        struct PlayerHUD
        {
            static constexpr unsigned List = 0xda4b0, DrawPlayer = 0x13c02f, DrawRectangle = 0xd71a0;
        };

        struct Rectangle
        {
            float X, Y, Width, Height;
            std::array<float, 4> Colour;
        };

        std::optional<blackout::ServiceRef<blackout::PointerInput>> s_Input;
        blackout::GuestFunction s_List{}, s_Rectangle{};
        thread_local bool s_Player{}, s_Rendered{}, s_Covered{};
        thread_local Clock::time_point s_VisibleUntil{};

        std::array<float, 4> colour(unsigned rgba)
        {
            return { float(rgba & 255) / 255.f, float((rgba >> 8) & 255) / 255.f, float((rgba >> 16) & 255) / 255.f, float(rgba >> 24) / 255.f };
        }

        void player(X86Context* cpu, std::uint8_t* base)
        {
            if (*blackout::GPointer<unsigned>(cpu->esp) != PlayerHUD::DrawPlayer)
                return HUDPlacement::drawList(cpu, base, s_List, false);
            s_Player = true;
            s_Covered = s_Rendered = false;
            HUDPlacement::drawList(cpu, base, s_List, true);
            s_Player = false;
            s_VisibleUntil = s_Rendered && !s_Covered ? Clock::now() + std::chrono::milliseconds(200) : Clock::time_point{};
        }

        void fade(X86Context* cpu, std::uint8_t* base)
        {
            if (s_Player)
            {
                struct Call
                {
                    unsigned Return;
                    blackout::GPointer<const Rectangle> Area;
                };

                const auto rect = blackout::GPointer<const Call>(cpu->esp)->Area;
                const auto size = GameCanvas::viewport();
                if (rect && rect->Width >= .9f * size[0] && rect->Height >= .9f * size[1] && rect->Colour[3] > .5f)
                    s_Covered = true;
            }
            s_Rectangle(cpu, base);
        }

        const char* key(int action)
        {
            return input::KeyboardMapping::operations().buttonKey(action);
        }

        void controls(const blackout::HUDCanvas& layer)
        {
            const auto layout = input::Bindings::layout();
            blackout::ControlCanvas canvas{ 0, 0, layer.Width, 480, layout.action(6), layout.action(7), (*s_Input)->keyboardActive(), {}, key, [](int action, bool keyboard, float x, float y, float size)
            {
                const auto id = keyboard ? PromptAtlas::names().find(("K:" + std::string(key(action))).c_str()) : PromptAtlas::names().find(ControllerArtwork::action(action).Icon);
                if (id)
                    GameCanvas::instance().sprite(id, x, y, size, size, 1);
                return id != 0;
            },
                                            [](const char* label, float size)
            {
                return GameCanvas::instance().measure(localization::Captions::render(label, true).c_str(), size);
            },
                                            [](const char* label, float x, float y, float size, unsigned tint)
            {
                GameCanvas::instance().text(localization::Captions::render(label, true).c_str(), x, y, size, colour(tint), true);
            },
                                            [](float x, float y, float right, float bottom, unsigned tint)
            {
                GameCanvas::instance().rectangle(x, y, right - x, bottom - y, colour(tint));
            },
                                            [](float x, float y, float bx, float by, float cx, float cy, unsigned tint)
            {
                GameCanvas::instance().triangle(x, y, bx, by, cx, cy, colour(tint));
            },
                                            [](float x, float y, float bx, float by, unsigned tint, float width)
            {
                GameCanvas::instance().line(x, y, bx, by, colour(tint), width);
            } };
            const auto gauges = input::AdaptiveTriggers::gauges();
            std::ranges::copy(gauges, canvas.Gauges);
            ControlHUD::draw(canvas);
        }
    }

    void ControlSurface::geometry()
    {
        if (s_Player)
            s_Rendered = true;
    }

    bool ControlSurface::publish(const blackout::ModAPI& api)
    {
        static constexpr blackout::HUDLayer s_Layer{ []
        {
            const auto request = *retail::MenuRequest::Current;
            return !(request && request->Page[0]) && Clock::now() < s_VisibleUntil;
        }, controls };
        return s_Input.emplace(api, blackout::PointerInputService) && api.registerHook(PlayerHUD::List, player, &s_List) &&
               api.registerHook(PlayerHUD::DrawRectangle, fade, &s_Rectangle) && api.publishService("hud.layer.blackout-runtime.controls", &s_Layer);
    }

    void ControlSurface::stop()
    {
        s_Input.reset();
        s_VisibleUntil = {};
    }
}
