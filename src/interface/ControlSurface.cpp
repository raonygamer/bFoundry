#include <foundry/interface/ControlSurface.hpp>

#include <foundry/black/FrontEnd.hpp>
#include <foundry/i18n/Captions.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/interface/GameCanvas.hpp>
#include <foundry/interface/HUDPlacement.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

#include <algorithm>

namespace foundry::interface
{
    /// Action order and styling of the trigger and binding overlay.
    namespace
    {
        /// What the game's actions do, by GamepadLayout's order.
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
        /// The actions shown, from the bottom up: crouch, switch weapon, grenade, interact, reload, fire and aim;
        /// a controller's triggers' are shown with their gauges.
        constexpr std::array<std::int32_t, 7> Shown = { 14, 11, 6, 2, 0, 7, 15 };
        /// Gamepad slot mapped to the left gauge.
        constexpr std::int32_t LeftTrigger = 6;
        constexpr std::int32_t RightTrigger = 7; ///< Gamepad slot mapped to the right gauge.

        /// Converts byte channels to the canvas colour range.
        ///
        /// @param red Red intensity.
        /// @param green Green intensity.
        /// @param blue Blue intensity.
        /// @param alpha Opacity.
        /// @return Components divided by 255 in RGBA order.
        constexpr GameCanvas::Colour RGBA(int red, int green, int blue, int alpha)
        {
            return { static_cast<float>(red) / 255.f, static_cast<float>(green) / 255.f, static_cast<float>(blue) / 255.f, static_cast<float>(alpha) / 255.f };
        }

        /// Highlight for a pressed trigger or fallback key label.
        constexpr GameCanvas::Colour Brass = RGBA(222, 191, 112, 245);
        /// Travel and actuation colour for an unpressed trigger.
        constexpr GameCanvas::Colour White = RGBA(241, 239, 226, 245);
        /// Translucent background beneath the trigger track.
        constexpr GameCanvas::Colour Backing = RGBA(10, 12, 10, 185);
        /// Resistance profile colour when a kickback effect is active.
        constexpr GameCanvas::Colour Kickback = RGBA(225, 96, 83, 220);
        constexpr GameCanvas::Colour Resistance = RGBA(188, 158, 90, 190); ///< Colour for steady resistance.
        constexpr GameCanvas::Colour Rail = RGBA(125, 125, 112, 215);      ///< Colour of the unfilled travel bar.
        /// The labels are the menus' text: white, at Apt's half intensity, as the game's gamma ramp brings it
        /// back up.
        constexpr GameCanvas::Colour LabelTint = ui::screens::Shaded;
        /// The overlay's layout is for a 720 line display.
        constexpr float LayoutLines = 720.f;
    }

    bool ControlSurface::Install(ui::FrameEnd& frameEnd)
    {
        if (!canvas.IsAvailable())
        {
            return false;
        }
        return frameEnd.Add("the controls beside the HUD", [this]
        {
            const black::FrontEnd* const frontEnd = black::FrontEnd::Get();
            if (controls && hud.IsPlayerHUDShown() && !(frontEnd && !frontEnd->GetPage().empty()) && canvas.Begin())
            {
                Draw();
                canvas.End();
            }
        });
    }

    std::string ControlSurface::Label(std::int32_t action) const
    {
        const std::string_view text = Labels[static_cast<std::size_t>(action)];
        return captions ? captions->Render(text, true) : std::string(text);
    }

    void ControlSurface::Track(const input::TriggerGauge& gauge, float x, float y, float scale)
    {
        const float width = 86.f * scale;
        canvas.Rectangle(x - scale, y - 8.f * scale, width + 2.f * scale, 12.f * scale, Backing);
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
            canvas.Rectangle(left, top, width / 10.f, y - top, force);
        }
        canvas.Rectangle(x, y, width, 3.f * scale, Rail);
        const GameCanvas::Colour state = gauge.Pressed ? Brass : White;
        if (gauge.Travel > 0.f)
        {
            canvas.Rectangle(x, y, width * gauge.Travel, 3.f * scale, state);
        }
        if (gauge.Actuation >= 0.f)
        {
            const float at = x + width * gauge.Actuation;
            canvas.Triangle(at - 3.f * scale, y - 10.f * scale, at + 3.f * scale, y - 10.f * scale, at, y - 6.f * scale, state);
            canvas.Line(at, y - 6.f * scale, at, y + 3.f * scale, state, std::max(1.f, scale));
        }
    }

    void ControlSurface::Hint(std::int32_t action, float x, float y, float scale, bool keyboard)
    {
        const std::string key = keyboard ? controls->GetMapping().ButtonKey(action) : std::string();
        if (keyboard && key.empty())
        {
            return;
        }
        const std::uint32_t image = keyboard ? atlas.Find("K:" + key) : atlas.Find(controls->GetArtwork().Action(action).Icon);
        const float size = 19.f * scale;
        // Text whose capitals are centred on the icon's middle.
        const float middle = y + .5f * size;
        const auto centred = [&](std::string_view text, float textX, float textSize, GameCanvas::Colour colour)
        {
            const ui::scene::CapitalBand capitals = canvas.Capitals(textSize);
            canvas.Text(text, textX, middle - capitals.Top - .5f * capitals.Height, textSize, colour, true);
        };
        float labelX = x + 24.f * scale;
        if (image != 0)
        {
            canvas.Sprite(image, x, y, size, size, 1.f);
        }
        else
        {
            centred(key, x, 12.f * scale, Brass);
            labelX = x + std::max(24.f, static_cast<float>(key.size()) * 8.f + 4.f) * scale;
        }
        centred(Label(action), labelX, 15.f * scale, LabelTint);
    }

    void ControlSurface::Draw()
    {
        const float height = 480.f;
        const float scale = height / LayoutLines;
        const bool keyboard = controls->GetDevice().IsKeyboardActive();
        const input::GamepadLayout layout = controls->GetBindings().GetLayout();
        const std::int32_t left = layout.Action(LeftTrigger);
        const std::int32_t right = layout.Action(RightTrigger);
        const float x = canvas.GetWidth() * .055f;
        const float bottom = height * .775f;
        float y = bottom - (keyboard ? 0.f : 54.f * scale);
        for (const std::int32_t action : Shown)
        {
            if (keyboard ? controls->GetMapping().ButtonKey(action).empty() : action == left || action == right)
            {
                continue;
            }
            y -= 21.f * scale;
            Hint(action, x, y, scale, keyboard);
        }
        if (keyboard || left < 0 || right < 0)
        {
            return;
        }
        const input::TriggerGauges gauges = controls->GetTriggers().GetGauges();
        const float separation = std::max(105.f * scale, 32.f * scale + canvas.Measure(Label(left), 15.f * scale));
        for (std::size_t side = 0; side < gauges.size(); ++side)
        {
            const float at = x + static_cast<float>(side) * separation;
            Hint(side != 0 ? right : left, at, bottom - 45.f * scale, scale, false);
            Track(gauges[side], at, bottom - 12.f * scale, scale);
        }
    }
}
