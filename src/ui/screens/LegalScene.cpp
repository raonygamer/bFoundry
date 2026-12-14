#include <foundry/ui/screens/LegalScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/components/Text.hpp>

namespace foundry::ui::screens
{
    std::unique_ptr<PageScene> LegalScene::Make(GPointer<const char>)
    {
        return std::unique_ptr<PageScene>(new LegalScene());
    }

    LegalScene::LegalScene()
    {
        auto& tree = GetNodes();
        const auto root = tree.GetRoot();
        *tree.Edit<scene::CanvasScaler>(root) = { .Reference = Stage };
        text = Box(tree, root, "legal", { 495.95f, 373.95f });
        tree.EditLayout(text).Align = { 0.5f, 0.5f };
        tree.Add<scene::Text>(text, scene::Text{ .Size = 15.f, .Tint = ShadedFromARGB(0xFF6F917C), .Align = { 0.5f, 0.f }, .WrapWidth = 495.95f });
        binding = GameStringText(text, "$FE_LEGALSCREENTEXT");
    }

    void LegalScene::Update(const scene::FrameTime& time, scene::SceneInput&)
    {
        auto& tree = GetNodes();
        if (!hasFont)
        {
            if (const auto font = GetMenuFont())
            {
                tree.Edit<scene::Text>(text)->Font = font.GetAddress();
                hasFont = true;
            }
        }
        binding.Refresh(tree);
        elapsed += time.Delta;
    }

    void LegalScene::FrontEndUpdate(black::FrontEnd& frontEnd)
    {
        // The final action in LegalScreen is on frame 91. Its reading time
        // is independent of how quickly the player wants to navigate menus.
        if (!routed && elapsed >= 90.f * FrameSeconds && frontEnd.PageState == black::FrontEnd::RunningPage && frontEnd.GetRequested().empty())
        {
            LegalNoticeFinished event;
            GetRuntime().GetEvents().Publish(event);
            routed = frontEnd.Open(event.Next);
        }
    }
}
