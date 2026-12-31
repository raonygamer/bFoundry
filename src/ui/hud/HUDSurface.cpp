#include <foundry/ui/hud/HUDSurface.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/interface/GameCanvas.hpp>
#include <foundry/interface/HUDPlacement.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/hud/HUDEvents.hpp>
#include <foundry/ui/hud/HUDScene.hpp>
#include <foundry/ui/hud/HealthPanel.hpp>
#include <foundry/ui/hud/WeaponPanel.hpp>
#include <foundry/ui/scene/SceneManager.hpp>

#include <memory>
#include <utility>

namespace foundry::ui::hud
{
    namespace
    {
        /// Space between the picture's edges and the plates: the title's safe area, 30 by 22 pixels, and the 16 by 5
        /// from a panel's frame to its plates.
        constexpr scene::Point SafeSpace = { 46.f, 27.f };
    }

    std::vector<HUDPanelEntry> HUDSurface::MakePanels()
    {
        std::vector<HUDPanelEntry> panels;
        panels.push_back({ .ID = "health", .Align = { 0.f, 0.f }, .Margin = { SafeSpace.X, SafeSpace.Y, 0.f, 0.f }, .Panel = std::make_unique<HealthPanel>() });
        panels.push_back({ .ID = "weapon", .Align = { 1.f, 0.f }, .Margin = { 0.f, SafeSpace.Y, SafeSpace.X, 0.f }, .Panel = std::make_unique<WeaponPanel>() });
        return panels;
    }

    bool HUDSurface::Install(ui::FrameEnd& frameEnd)
    {
        const bool installed = canvas.IsAvailable() && frameEnd.Add("the player's HUD panels", [this]
        {
            Update();
        });
        hud.SetPanelsReplaced(installed);
        return installed;
    }

    void HUDSurface::Close()
    {
        if (scene && GetRuntime().GetScenes().Contains(scene))
            GetRuntime().GetScenes().Remove(*scene);
        scene = nullptr;
        stale = false;
    }

    void HUDSurface::Update()
    {
        auto& scenes = GetRuntime().GetScenes();
        if (scene && !scenes.Contains(scene))
            scene = nullptr;
        const std::optional<interface::HUDPlacement::Panels> shown = hud.TakePanels();
        if (stale || !black::World::Get())
            Close();
        const std::optional<HUDState> state = shown ? HUDState::Read() : std::nullopt;
        if (!state)
        {
            if (scene)
                scene->Hide();
            return;
        }
        if (!scene)
        {
            std::vector<HUDPanelEntry> panels = MakePanels();
            HUDBuilding building(panels);
            GetRuntime().GetEvents().Publish(building);
            scene = &scenes.Push<HUDScene>(std::move(panels));
        }
        scene->Show(*state, shown->Fade);
    }
}
