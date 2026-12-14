#include <foundry/ui/screens/ControllerNoticeScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

namespace foundry::ui::screens
{
    std::unique_ptr<PageScene> ControllerNoticeScene::Make()
    {
        ControllerNoticeBuilding notice;
        notice.Message = options::NativeOption::Text(game::NameHash("FE_CONTROLLERDISCONNECTED"));
        GetRuntime().GetEvents().Publish(notice);
        return std::unique_ptr<PageScene>(new ControllerNoticeScene(std::move(notice.Message)));
    }

    ControllerNoticeScene::ControllerNoticeScene(std::string message)
    {
        using namespace scene;
        SetLayer(SceneLayer::Overlay);
        SetInteractive(false);
        auto& tree = GetNodes();
        const auto root = tree.GetRoot();
        *tree.Edit<CanvasScaler>(root) = { .Reference = Stage };
        const auto border = Box(tree, root, "notice", { 409.f, 247.f });
        tree.EditLayout(border).Align = { 0.5f, 0.5f };
        tree.EditLayout(border).Padding = { 1.f, 1.f, 1.f, 1.f };
        tree.Add<Fill>(border, Fill{ .Tint = ShadedFromARGB(0x80808080) });
        const auto panel = tree.Create(border, "panel");
        tree.Add<Fill>(panel, Fill{ .Tint = ShadedFromARGB(0xFF000000) });
        const auto text = Box(tree, panel, "message", { 338.f, 129.f });
        tree.EditLayout(text).Align = { 0.5f, 0.75f };
        tree.Add<Text>(text, Text{ .Value = std::move(message), .Size = 19.f, .Tint = ShadedFromARGB(0xFF6F917C), .Font = GetMenuFont().GetAddress(), .WrapWidth = 338.f });
    }
}
