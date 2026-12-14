#include <foundry/ui/screens/MissionCompleteScene.hpp>

#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>

#include <algorithm>

namespace foundry::ui::screens
{
    std::unique_ptr<PageScene> MissionCompleteScene::Make(GPointer<const char>)
    {
        return std::make_unique<MissionCompleteScene>();
    }

    MissionCompleteScene::MissionCompleteScene() :
        banner(GetNodes(), true)
    {
        *GetNodes().Edit<scene::CanvasScaler>(GetNodes().GetRoot()) = { .Reference = Stage, .FollowsUIScale = false };
    }

    void MissionCompleteScene::Update(const scene::FrameTime& time, scene::SceneInput&)
    {
        const bool animate = interface::MenuTiming::HasAnimations();
        frame = animate ? std::min(20.f, frame + MovieMilliseconds(time.Delta) / (1000.f * FrameSeconds)) : 20.f;
        banner.Show(GetNodes(), frame, animate);
    }
}
