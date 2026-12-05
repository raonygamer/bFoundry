#include <blackout/interface/ControlSurface.hpp>

#include <blackout/Runner.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>
#include <blackout/i18n/Captions.hpp>
#include <blackout/input/Controls.hpp>
#include <blackout/interface/GameCanvas.hpp>
#include <blackout/interface/HUDPlacement.hpp>

#include <blackout/HookGroup.hpp>

#include <bjit/HostCall.hpp>

#include <algorithm>

namespace blackout::interface
{
    namespace
    {
        // The frame's end, once the scene is finished and before the display: call the
        // scene's finish; mov eax, [display]; call.
        constexpr game::CodeSite SceneFinished = { 0x0020F8BA, "E8 ? ? ? ? A1 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 8B" };
        constexpr bjit::Address AfterFinish = 5;

        // What the game's actions do, by GamepadLayout's order.
        constexpr std::array<std::string_view, input::GamepadLayout::Count> Labels = {
            "RELOAD",
            "MELEE",
            "INTERACT",
            "SUPPRESSOR",
            "BLACK BUTTON",
            "NEXT TRACK",
            "GRENADE",
            "FIRE",
            "FIRE MODE",
            "HEALTH PACK",
            "PREVIOUS WEAPON",
            "SWITCH WEAPON",
            "PAUSE",
            "OBJECTIVES",
            "CROUCH",
            "AIM",
        };
        // The actions shown, from the bottom up: crouch, switch weapon, grenade, interact,
        // reload, fire and aim; a controller's triggers' are shown with their gauges.
        constexpr std::array<std::int32_t, 7> Shown = { 14, 11, 6, 2, 0, 7, 15 };
        // The actions the triggers stand for.
        constexpr std::int32_t LeftTrigger = 6;
        constexpr std::int32_t RightTrigger = 7;

        constexpr GameCanvas::Colour rgba(int red, int green, int blue, int alpha)
        {
            return { static_cast<float>(red) / 255.f, static_cast<float>(green) / 255.f, static_cast<float>(blue) / 255.f, static_cast<float>(alpha) / 255.f };
        }

        constexpr GameCanvas::Colour Brass = rgba(222, 191, 112, 245);
        constexpr GameCanvas::Colour White = rgba(241, 239, 226, 245);
        constexpr GameCanvas::Colour Backing = rgba(10, 12, 10, 185);
        constexpr GameCanvas::Colour Kickback = rgba(225, 96, 83, 220);
        constexpr GameCanvas::Colour Resistance = rgba(188, 158, 90, 190);
        constexpr GameCanvas::Colour Rail = rgba(125, 125, 112, 215);
        // The overlay's layout is for a 720 line display.
        constexpr float LayoutLines = 720.f;
    }

    bool ControlSurface::install(HookGroup& hooks)
    {
        constexpr std::array sites = { SceneFinished };
        if (!m_Canvas.available() || !game::present(game::CodeSearch(*runner().Recompiler), "the controls beside the HUD", sites))
        {
            return false;
        }
        hooks.hookInstruction(SceneFinished.Address + AfterFinish, [this](bjit::InstructionContext&)
        {
            const fixes::layout::FrontEnd* const frontEnd = fixes::layout::FrontEnd::current();
            if (m_Controls && m_HUD.playerHUDShown() && !(frontEnd && !frontEnd->page().empty()) && m_Canvas.begin())
            {
                draw();
                m_Canvas.end();
            }
        });
        return true;
    }

    std::string ControlSurface::label(std::int32_t action) const
    {
        const std::string_view text = Labels[static_cast<std::size_t>(action)];
        return m_Captions ? m_Captions->render(text, true) : std::string(text);
    }

    void ControlSurface::track(const input::TriggerGauge& gauge, float x, float y, float scale)
    {
        const float width = 86.f * scale;
        m_Canvas.rectangle(x - scale, y - 8.f * scale, width + 2.f * scale, 12.f * scale, Backing);
        const GameCanvas::Colour force = gauge.Kickback ? Kickback : Resistance;
        for (std::size_t step = 0; step < gauge.Resistance.size(); ++step)
        {
            const float amount = gauge.Resistance[step];
            if (amount <= 0.f)
            {
                continue;
            }
            const float left = x + width * static_cast<float>(step) / 10.f;
            const float top = y - (2.f + 5.f * amount) * scale;
            m_Canvas.rectangle(left, top, width / 10.f, y - top, force);
        }
        m_Canvas.rectangle(x, y, width, 3.f * scale, Rail);
        const GameCanvas::Colour state = gauge.Pressed ? Brass : White;
        if (gauge.Travel > 0.f)
        {
            m_Canvas.rectangle(x, y, width * gauge.Travel, 3.f * scale, state);
        }
        if (gauge.Actuation >= 0.f)
        {
            const float at = x + width * gauge.Actuation;
            m_Canvas.triangle(at - 3.f * scale, y - 10.f * scale, at + 3.f * scale, y - 10.f * scale, at, y - 6.f * scale, state);
            m_Canvas.line(at, y - 6.f * scale, at, y + 3.f * scale, state, std::max(1.f, scale));
        }
    }

    void ControlSurface::hint(std::int32_t action, float x, float y, float scale, bool keyboard)
    {
        const std::string key = keyboard ? m_Controls->mapping().buttonKey(action) : std::string();
        if (keyboard && key.empty())
        {
            return;
        }
        const std::uint32_t image = keyboard ? m_Atlas.find("K:" + key) : m_Atlas.find(m_Controls->artwork().action(action).Icon);
        const float size = 19.f * scale;
        float labelX = x + 24.f * scale;
        if (image != 0)
        {
            m_Canvas.sprite(image, x, y, size, size, 1.f);
        }
        else
        {
            m_Canvas.text(key, x, y + 3.f * scale, 12.f * scale, Brass, true);
            labelX = x + std::max(24.f, static_cast<float>(key.size()) * 8.f + 4.f) * scale;
        }
        m_Canvas.text(label(action), labelX, y + 2.f * scale, 15.f * scale, White, true);
    }

    void ControlSurface::draw()
    {
        const float height = 480.f;
        const float scale = height / LayoutLines;
        const bool keyboard = m_Controls->device().keyboardActive();
        const input::GamepadLayout layout = m_Controls->bindings().layout();
        const std::int32_t left = layout.action(LeftTrigger);
        const std::int32_t right = layout.action(RightTrigger);
        const float x = m_Canvas.width() * .055f;
        const float bottom = height * .775f;
        float y = bottom - (keyboard ? 0.f : 54.f * scale);
        for (const std::int32_t action : Shown)
        {
            if (keyboard ? m_Controls->mapping().buttonKey(action).empty() : action == left || action == right)
            {
                continue;
            }
            y -= 21.f * scale;
            hint(action, x, y, scale, keyboard);
        }
        if (keyboard || left < 0 || right < 0)
        {
            return;
        }
        const input::TriggerGauges gauges = m_Controls->triggers().gauges();
        const float separation = std::max(105.f * scale, 32.f * scale + m_Canvas.measure(label(left), 15.f * scale));
        for (std::size_t side = 0; side < gauges.size(); ++side)
        {
            const float at = x + static_cast<float>(side) * separation;
            hint(side != 0 ? right : left, at, bottom - 45.f * scale, scale, false);
            track(gauges[side], at, bottom - 12.f * scale, scale);
        }
    }
}
