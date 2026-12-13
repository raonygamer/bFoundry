#include <foundry/ui/animation/SelectorLayout.hpp>

#include <foundry/ui/ClipGeometry.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::ui::animation
{
    namespace
    {
        /// The frame the selector stands open on a row.
        constexpr std::uint32_t OpenFrame = 9;
        constexpr float StageWidth = 640.f;       ///< Width of the authored 4:3 stage in movie units.
        constexpr std::uint32_t MostParents = 32; ///< Bound on the ancestor walk for the stage transform.

        /// Indices into each cached pose.
        ///
        /// @note BLACK places these parts at successive odd depths 1, 3, 5, 7, 9 and 11 in ButtonSelector.
        enum Part : std::uint32_t
        {
            /// Highlight spanning the two ticks.
            Box,
            /// Line from the left tick toward the outer edge.
            LeftArm,
            /// Line from the right tick toward the outer edge.
            RightArm,
            /// Inner endpoint of the right arm.
            RightTick,
            /// Inner endpoint of the left arm.
            LeftTick,
            Scan ///< Moving highlight scaled with the box.
        };

        constexpr std::int32_t LeftArmDepth = 3;   ///< Depth of the stroke extending to the left.
        constexpr std::int32_t RightArmDepth = 5;  ///< Depth of the stroke extending to the right.
        constexpr std::int32_t LastPartDepth = 11; ///< Last depth participating in the fit.
    }

    void SelectorLayout::Bind(GPointer<apt::CIH> selectorClip, GPointer<apt::CIH> anchor)
    {
        rowOrigin.reset();
        // The pause menu's timeline slides Main's children one by one. Its first frame with
        // an action is the pose that takes input, before the sequence that leaves: the row
        // is measured there, so that its two columns travel together both ways.
        if (anchor && selectorClip && anchor->Parent == selectorClip->Parent)
        {
            const GPointer<const apt::Character> page = anchor->Parent->GetCharacter();
            std::optional<float> rowX;
            for (std::uint32_t frame = 0; page && page->Frames && frame < page->Count; ++frame)
            {
                const apt::TimelineFrame& commands = page->Frames[frame];
                bool action = false;
                for (std::uint32_t index = 0; commands.Commands && index < commands.Count; ++index)
                {
                    const GPointer<const apt::FrameCommand> command = commands.Commands[index];
                    if (!command)
                    {
                        continue;
                    }
                    if (command->Type == apt::FrameCommand::ActionType)
                    {
                        action = true;
                    }
                    else if (command->PlacesWithMatrix() && command->Depth == static_cast<std::uint32_t>(anchor->GetDepth()))
                    {
                        rowX = command->Transform.X;
                    }
                }
                if (action && rowX)
                {
                    rowOrigin = rowX;
                    break;
                }
            }
        }
        selector = selectorClip;
        character = selectorClip ? selectorClip->GetCharacter() : nullptr;
        poses.clear();
        armBounds = {};
        if (!character || !character->Frames || character->Count <= OpenFrame)
        {
            return;
        }
        poses.resize(character->Count);
        for (std::uint32_t frame = 0; frame < poses.size(); ++frame)
        {
            Pose& pose = poses[frame];
            if (frame != 0)
            {
                pose = poses[frame - 1];
            }
            const apt::TimelineFrame& commands = character->Frames[frame];
            for (std::uint32_t index = 0; commands.Commands && index < commands.Count; ++index)
            {
                const GPointer<const apt::FrameCommand> command = commands.Commands[index];
                if (command && command->PlacesWithMatrix() && command->Depth <= LastPartDepth && command->Depth % 2 != 0)
                {
                    pose[command->Depth / 2] = command->Transform;
                }
            }
        }
    }

    void SelectorLayout::Place(const MenuFrame& frame)
    {
        const GPointer<apt::CIH> selectorClip = frame.Main->Child("ButtonSelector");
        const GPointer<const apt::Character> selectorCharacter = selectorClip ? selectorClip->GetCharacter() : nullptr;
        if (selectorClip != selector || selectorCharacter != character)
        {
            Bind(selectorClip, frame.Main->Child("ToggleCrouch"));
        }
        fitted = false;
        if (!poses.empty() && selectorClip->GetSprite()->Frame < poses.size())
        {
            Fit(frame);
        }
    }

    void SelectorLayout::Fit(const MenuFrame& frame)
    {
        const Pose& open = poses[OpenFrame];
        const float innerLeft = open[LeftTick].X;
        const float innerRight = open[RightTick].X;
        if (innerRight <= innerLeft)
        {
            return;
        }
        for (std::size_t side = 0; side < armBounds.size(); ++side)
        {
            if (armBounds[side].IsValid())
            {
                continue;
            }
            const GPointer<apt::CIH> arm = selector->ChildAtDepth(side == 0 ? LeftArmDepth : RightArmDepth);
            if (!arm)
            {
                return;
            }
            armBounds[side] = frame.Geometry.LocalBounds(arm);
            if (!armBounds[side].IsValid())
            {
                return;
            }
        }
        // The selector's space on the stage, which only scales and moves it.
        float origin = 0.f;
        float scale = 1.f;
        GPointer<apt::CIH> node = selector;
        for (std::uint32_t count = 0; node && count < MostParents; ++count, node = node->Parent)
        {
            const apt::Matrix& m = node->Matrix;
            if (m.B != 0.f || m.C != 0.f || m.A <= 0.f)
            {
                return;
            }
            origin = m.A * origin + (node == selector ? rowOrigin.value_or(m.X) : m.X);
            scale *= m.A;
        }
        const float inset = ClipGeometry::GetStageInset();
        const float outerLeft = open[LeftArm].X + armBounds[0].Left * open[LeftArm].A;
        const float outerRight = open[RightArm].X + armBounds[1].Right * open[RightArm].A;
        const bool openLeft = origin + outerLeft * scale <= 0.f;
        const bool openRight = origin + outerRight * scale >= StageWidth;
        if (openLeft == openRight)
        {
            return;
        }
        const float leftEdge = (-inset - origin) / scale;
        const float rightEdge = (StageWidth + inset - origin) / scale;
        left = openLeft ? std::min(innerLeft, leftEdge + outerRight - innerRight) : innerLeft;
        right = openRight ? std::max(innerRight, rightEdge - (innerLeft - outerLeft)) : innerRight;
        const float stretch = (right - left) / (innerRight - innerLeft);
        const auto map = [&](float x)
        {
            return left + (x - innerLeft) * stretch;
        };
        const Pose& pose = poses[selector->GetSprite()->Frame];
        for (GPointer<apt::CIH> part = selector->GetFirstChild(); part; part = part->Next)
        {
            const std::int32_t layer = part->GetDepth();
            if (layer < 1 || layer > LastPartDepth || layer % 2 == 0)
            {
                continue;
            }
            const auto index = static_cast<std::uint32_t>(layer / 2);
            apt::Matrix& m = part->Matrix;
            const apt::Matrix& authored = pose[index];
            if (index == LeftArm || index == RightArm)
            {
                const bool nearLeft = index == LeftArm;
                const apt::Bounds& bounds = armBounds[index - LeftArm];
                const float tick = pose[nearLeft ? LeftTick : RightTick].X;
                const float outer = authored.X + (nearLeft ? bounds.Left : bounds.Right) * authored.A;
                const float moved = map(tick);
                // The arm on the bounded side keeps its junction with the rail; the other
                // reaches the display's edge.
                float end = outer;
                if (nearLeft && openLeft)
                {
                    end = std::min(outer, leftEdge);
                }
                else if (!nearLeft && openRight)
                {
                    end = std::max(outer, rightEdge);
                }
                if (std::abs(outer - tick) < .001f || (std::abs(moved - tick) < .001f && end == outer))
                {
                    continue;
                }
                const float factor = (end - moved) / (outer - tick);
                m.A = authored.A * factor;
                m.X = moved + (authored.X - tick) * factor;
            }
            else
            {
                m.X = map(authored.X);
                if (index == Box || index == Scan)
                {
                    m.A = authored.A * stretch;
                }
            }
        }
        fitted = true;
    }

    float SelectorLayout::RightEdge(GPointer<apt::CIH> selectorClip) const noexcept
    {
        if (!selectorClip || selectorClip != selector || poses.empty())
        {
            return 0.f;
        }
        return fitted ? right : poses[OpenFrame][RightTick].X;
    }

    void SelectorLayout::Measure(GPointer<apt::CIH> selectorClip, float& leftTick, float& rightTick) const noexcept
    {
        if (fitted && selectorClip == selector)
        {
            leftTick = left;
            rightTick = right;
        }
    }
}
