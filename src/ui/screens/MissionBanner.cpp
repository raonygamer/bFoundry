#include <foundry/ui/screens/MissionBanner.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <utility>

#include <algorithm>
#include <cmath>

namespace foundry::ui::screens
{
    using namespace scene;

    namespace
    {
        /// Two diminishing rebounds after the caption lands.
        /// @param age Frames from impact, negative during the approach.
        /// @return Extra scale above the resting size.
        float Rebound(float age) noexcept
        {
            return 0.1f * std::max(0.f, 2.f - std::abs(age - 2.f)) + 0.05f * std::max(0.f, 2.f - std::abs(age - 6.f));
        }
    }

    MissionBanner::MissionBanner(NodeTree& tree, bool success) :
        complete(success)
    {
        const auto root = tree.GetRoot();
        const auto first = tree.FirstChild(root);
        const auto banner = tree.Create(root, "announcement");
        if (first)
        {
            tree.MoveBefore(banner, first);
        }
        backdrop = tree.Create(banner, "backdrop");
        tree.Add<Fill>(backdrop, Fill{ .Tint = ShadedFromARGB(complete ? 0xFF000000 : 0xFF091010) });
        const auto stage = tree.Create(banner, "message");
        tree.Add<CanvasScaler>(stage, CanvasScaler{ .Scaling = CanvasScaler::Mode::Bounded, .Reference = Stage });
        caption = Box(tree, stage, "caption", { 536.f, 120.f });
        auto& field = tree.EditLayout(caption);
        field.Align = { 0.5f, 0.5f };
        field.Margin.Bottom = 80.f;
        tree.EditTransform(caption).Pivot = { 0.5f, 0.5f };
        tree.Add<Text>(caption, Text{ .Size = 60.f, .Tint = Shaded, .Align = { 0.5f, 0.5f }, .WrapWidth = 536.f });
        label = GameStringText(caption, complete ? "$FE_DEMOMISSIONCOMPLETE" : "$FE_MISSIONFAILED");
        if (complete)
        {
            logo = Box(tree, stage, "logo", { 128.f, 16.f });
            tree.EditLayout(logo).Align = { 0.5f, 0.75f };
            tree.Add<Image>(logo, Image{ .ID = TexturePage("core", 0), .UV = { 0.f, 0.f, 1.f, 0.125f }, .Tint = Shaded });
        }
        tree.EditTransform(banner).Visible = false;
    }

    bool MissionBanner::TakeShake()
    {
        return std::exchange(shake, false);
    }

    void MissionBanner::Show(NodeTree& tree, float frame, bool animate)
    {
        const auto banner = tree.Parent(backdrop);
        const bool visible = complete || frame < 78.f;
        if (visible != tree.GetTransform(banner).Visible)
        {
            tree.EditTransform(banner).Visible = visible;
        }
        const float impact = complete ? 11.f : 39.f;
        if (!landed && frame >= impact)
        {
            landed = true;
            MissionBannerShown event;
            event.Complete = complete;
            event.Shake = !complete && animate;
            GetRuntime().GetEvents().Publish(event);
            shake = event.Shake && !complete;
        }
        if (!visible)
        {
            return;
        }
        label.Refresh(tree);
        const auto font = GetBigFont();
        if (font && tree.GetComponent<Text>(caption)->Font != font.GetAddress())
        {
            tree.Edit<Text>(caption)->Font = font.GetAddress();
        }
        const float approach = std::clamp(1.f + (frame - impact) / 11.f, 0.f, 1.f);
        const float weight = approach * approach;
        float scale = 4.f - 3.f * weight;
        float opacity = 0.1f + 0.9f * weight;
        if (complete)
        {
            // MissionComplete character 6 lands on frame 11. Its logo responds one frame later at half amplitude.
            scale += Rebound(frame - impact);
            const float echo = 1.f + 0.5f * Rebound(frame - impact - 1.f);
            if (tree.GetTransform(logo).Scale.X != echo)
            {
                tree.EditTransform(logo).Scale = { echo, echo };
            }
        }
        else
        {
            const float fade = std::min(frame / 29.f, (60.f - frame) / 13.f);
            tree.EditTransform(backdrop).Opacity = 0.6f * std::clamp(fade, 0.f, 1.f);
            if (frame < impact - 11.f)
            {
                opacity = 0.f;
            }
            if (frame > impact)
            {
                scale += Rebound(frame - impact);
                opacity = std::clamp((78.f - frame) / 18.f, 0.f, 1.f);
            }
        }
        const Point zoom = { scale, scale };
        if (tree.GetTransform(caption).Scale != zoom || tree.GetTransform(caption).Opacity != opacity)
        {
            auto& transform = tree.EditTransform(caption);
            transform.Scale = zoom;
            transform.Opacity = opacity;
        }
    }
}
