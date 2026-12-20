#include <foundry/interface/ControlSurface.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/interface/GameCanvas.hpp>
#include <foundry/interface/HUDPlacement.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/screens/ControlOverlay.hpp>

#include <atomic>

namespace foundry::interface
{
    namespace
    {
        std::atomic<bool> Enabled = true; ///< Player preference, independent of temporary HUD suppression.
    }

    void ControlSurface::SetEnabled(bool enabled) noexcept
    {
        Enabled = enabled;
    }

    bool ControlSurface::IsEnabled() noexcept
    {
        return Enabled;
    }

    bool ControlSurface::Install(ui::FrameEnd& frameEnd)
    {
        if (!canvas.IsAvailable())
            return false;
        return frameEnd.Add("the controls beside the HUD", [this, overlay = static_cast<ui::screens::ControlOverlay*>(nullptr)]() mutable
        {
            auto& scenes = GetRuntime().GetScenes();
            if (overlay && !scenes.Contains(overlay))
                overlay = nullptr;
            bool show = IsEnabled() && controls && hud.IsPlayerHUDShown() && !scenes.CapturesInput();
            if (show)
            {
                const auto* frontEnd = black::FrontEnd::Get();
                show = !frontEnd || frontEnd->GetPage().empty();
            }
            if (show && !overlay)
                overlay = &scenes.Push<ui::screens::ControlOverlay>(*controls, atlas, captions);
            else if (!show && overlay)
            {
                scenes.Remove(*overlay);
                overlay = nullptr;
            }
        });
    }
}
