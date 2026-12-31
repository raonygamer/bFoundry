#include <foundry/ui/hud/HUDScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/ui/hud/HUDEvents.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/NodeTree.hpp>

#include <utility>

namespace foundry::ui::hud
{
    using namespace scene;

    HUDScene::HUDScene(std::vector<HUDPanelEntry> entries) :
        panels(std::move(entries))
    {
        std::erase_if(panels, [](const HUDPanelEntry& entry)
        {
            return !entry.Panel;
        });
        SetLayer(SceneLayer::HUD);
        SetModal(false);
        SetInteractive(false);
        NodeTree& tree = GetNodes();
        // The title's HUD is laid out on 640 by 480 pixels.
        tree.Edit<CanvasScaler>(tree.GetRoot())->Reference = { 640.f, 480.f };
        canvas = tree.Create(tree.GetRoot(), "hud");
        tree.EditTransform(canvas).Visible = false;
    }

    void HUDScene::Enter()
    {
        NodeTree& tree = GetNodes();
        for (const HUDPanelEntry& entry : panels)
        {
            const NodeID node = tree.Create(canvas, entry.ID);
            Layout& layout = tree.EditLayout(node);
            layout.Width = layout.Height = Length::Fit();
            layout.Align = entry.Align;
            layout.Margin = entry.Margin;
            entry.Panel->Construct(tree, node);
        }
        HUDOpened opened(*this);
        GetRuntime().GetEvents().Publish(opened);
    }

    void HUDScene::Show(const HUDState& current, Colour fade)
    {
        state = current;
        Transform shown = GetNodes().GetTransform(canvas);
        shown.Visible = true;
        // What lies over a colour mixes into it by its opacity, whatever the opacity of the colour under it.
        for (std::size_t channel = 0; channel < shown.Colour.Multiply.size(); ++channel)
        {
            shown.Colour.Multiply[channel] = 1.f - fade[3];
            shown.Colour.Add[channel] = fade[channel] * fade[3];
        }
        if (shown != GetNodes().GetTransform(canvas))
            GetNodes().EditTransform(canvas) = shown;
    }

    void HUDScene::Hide()
    {
        state.reset();
        if (GetNodes().GetTransform(canvas).Visible)
            GetNodes().EditTransform(canvas).Visible = false;
    }

    NodeID HUDScene::FindPanel(std::string_view id) const noexcept
    {
        return GetNodes().Find(canvas, id);
    }

    void HUDScene::Update(const FrameTime& time, SceneInput&)
    {
        if (!state)
            return;
        for (const HUDPanelEntry& entry : panels)
            entry.Panel->Update(GetNodes(), *state, started ? time.Delta : 0.f);
        started = true;
    }
}
