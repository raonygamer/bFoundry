#include "ControlHUD.hpp"
#include <algorithm>
#include <blackout/ControlHUD.hpp>
#include <cstring>

namespace presentation
{
    constexpr uint32_t rgba(unsigned red, unsigned green, unsigned blue, unsigned alpha)
    {
        return red | (green << 8) | (blue << 16) | (alpha << 24);
    }

    constexpr const char* s_Labels[] = {
        "RELOAD", "MELEE", "INTERACT", "SUPPRESSOR", "BLACK BUTTON", "NEXT TRACK", "GRENADE", "FIRE",
        "FIRE MODE", "HEALTH PACK", "PREVIOUS WEAPON", "SWITCH WEAPON", "PAUSE", "OBJECTIVES", "CROUCH", "AIM"
    };
    constexpr uint32_t s_Brass = rgba(222, 191, 112, 245);
    constexpr uint32_t s_White = rgba(241, 239, 226, 245);

    void ControlHUD::track(const blackout::ControlCanvas& hud, const blackout::TriggerGauge& gauge, float x, float y, float scale)
    {
        const float width = 86 * scale;
        hud.rectangle(x - scale, y - 8 * scale, x + width + scale, y + 4 * scale, rgba(10, 12, 10, 185));
        const uint32_t force_color = gauge.Kickback ? rgba(225, 96, 83, 220) : rgba(188, 158, 90, 190);
        for (int i = 0; i < 10; ++i)
        {
            float force = gauge.Resistance[i];
            if (force <= 0)
                continue;
            hud.rectangle(x + width * i / 10, y - (2 + 5 * force) * scale, x + width * (i + 1) / 10, y, force_color);
        }
        hud.rectangle(x, y, x + width, y + 3 * scale, rgba(125, 125, 112, 215));
        if (gauge.Travel > 0)
            hud.rectangle(x, y, x + width * gauge.Travel, y + 3 * scale, gauge.Pressed ? s_Brass : s_White);
        if (gauge.Actuation >= 0)
        {
            float at = x + width * gauge.Actuation;
            uint32_t color = gauge.Pressed ? s_Brass : s_White;
            hud.triangle(at - 3 * scale, y - 10 * scale, at + 3 * scale, y - 10 * scale, at, y - 6 * scale, color);
            hud.line(at, y - 6 * scale, at, y + 3 * scale, color, std::max(1.f, scale));
        }
    }

    void ControlHUD::hint(const blackout::ControlCanvas& hud, int action, float x, float y, float scale, bool keyboard)
    {
        const char* key = keyboard ? hud.key(action) : "";
        if (keyboard && !*key)
            return;
        float labelX = x + 24 * scale;
        if (!hud.icon(action, keyboard, x, y, 19 * scale))
        {
            hud.text(key, x, y + 3 * scale, 12 * scale, s_Brass);
            labelX = x + std::max(24.f, float(std::strlen(key)) * 8.f + 4.f) * scale;
        }
        hud.text(s_Labels[action], labelX, y + 2 * scale, 15 * scale, s_White);
    }

    void ControlHUD::draw(const blackout::ControlCanvas& hud)
    {
        const float scale = hud.Height / 720.f;
        if (scale <= 0)
            return;
        const float xOrigin = hud.Left + hud.Width * .055f;
        const float bottom = hud.Top + hud.Height * .775f;
        constexpr std::array actions{ 14, 11, 6, 2, 0, 7, 15 };
        float y = bottom - (hud.Keyboard ? 0 : 54 * scale);
        for (int action : actions)
        {
            if (hud.Keyboard ? !*hud.key(action) : action == hud.LeftTrigger || action == hud.RightTrigger)
                continue;
            y -= 21 * scale;
            hint(hud, action, xOrigin, y, scale, hud.Keyboard);
        }
        if (hud.Keyboard || hud.LeftTrigger < 0 || hud.LeftTrigger >= 16 ||
            hud.RightTrigger < 0 || hud.RightTrigger >= 16)
            return;
        float separation = std::max(105 * scale, 32 * scale + hud.textWidth(s_Labels[hud.LeftTrigger], 15 * scale));
        for (int i = 0; i < 2; ++i)
        {
            float x = xOrigin + i * separation;
            hint(hud, i ? hud.RightTrigger : hud.LeftTrigger, x, bottom - 45 * scale, scale, false);
            track(hud, hud.Gauges[i], x, bottom - 12 * scale, scale);
        }
    }

    bool ControlHUD::publish(const blackout::ModAPI& api, const char*)
    {
        static constexpr blackout::ControlHUD s_Provider{ draw };
        return api.publishService(blackout::ControlHUDService, &s_Provider);
    }
}
