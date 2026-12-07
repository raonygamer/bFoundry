#include <foundry/ui/animation/SelectorLayout.hpp>

#include <foundry/ui/ClipGeometry.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::ui::animation
{
    namespace
    {
        // The frame the selector stands open on a row.
        constexpr std::uint32_t OpenFrame = 9;
        constexpr float StageWidth = 640.f;
        constexpr std::uint32_t MostParents = 32;

        // The selector's parts, at depths 1, 3, 5, 7, 9 and 11.
        enum Part : std::uint32_t
        {
            Box,
            LeftArm,
            RightArm,
            RightTick,
            LeftTick,
            Scan
        };

        constexpr std::int32_t LeftArmDepth = 3;
        constexpr std::int32_t RightArmDepth = 5;
        constexpr std::int32_t LastPartDepth = 11;
    }

    void SelectorLayout::bind(GPointer<apt::CIH> selector, GPointer<apt::CIH> anchor)
    {
        m_RowOrigin.reset();
        // The pause menu's timeline slides Main's children one by one. Its first frame with
        // an action is the pose that takes input, before the sequence that leaves: the row
        // is measured there, so that its two columns travel together both ways.
        if (anchor && selector && anchor->Parent == selector->Parent)
        {
            const GPointer<const apt::Character> page = anchor->Parent->character();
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
                    else if (command->placesWithMatrix() && command->Depth == static_cast<std::uint32_t>(anchor->depth()))
                    {
                        rowX = command->Transform.X;
                    }
                }
                if (action && rowX)
                {
                    m_RowOrigin = rowX;
                    break;
                }
            }
        }
        m_Selector = selector;
        m_Character = selector ? selector->character() : nullptr;
        m_Poses.clear();
        m_ArmBounds = {};
        if (!m_Character || !m_Character->Frames || m_Character->Count <= OpenFrame)
        {
            return;
        }
        m_Poses.resize(m_Character->Count);
        for (std::uint32_t frame = 0; frame < m_Poses.size(); ++frame)
        {
            Pose& pose = m_Poses[frame];
            if (frame != 0)
            {
                pose = m_Poses[frame - 1];
            }
            const apt::TimelineFrame& commands = m_Character->Frames[frame];
            for (std::uint32_t index = 0; commands.Commands && index < commands.Count; ++index)
            {
                const GPointer<const apt::FrameCommand> command = commands.Commands[index];
                if (command && command->placesWithMatrix() && command->Depth <= LastPartDepth && command->Depth % 2 != 0)
                {
                    pose[command->Depth / 2] = command->Transform;
                }
            }
        }
    }

    void SelectorLayout::place(const MenuFrame& frame)
    {
        const GPointer<apt::CIH> selector = frame.Main->child("ButtonSelector");
        const GPointer<const apt::Character> character = selector ? selector->character() : nullptr;
        if (selector != m_Selector || character != m_Character)
        {
            bind(selector, frame.Main->child("ToggleCrouch"));
        }
        m_Fitted = false;
        if (!m_Poses.empty() && selector->sprite()->Frame < m_Poses.size())
        {
            fit(frame);
        }
    }

    void SelectorLayout::fit(const MenuFrame& frame)
    {
        const Pose& open = m_Poses[OpenFrame];
        const float left = open[LeftTick].X;
        const float right = open[RightTick].X;
        if (right <= left)
        {
            return;
        }
        for (std::size_t side = 0; side < m_ArmBounds.size(); ++side)
        {
            if (m_ArmBounds[side].valid())
            {
                continue;
            }
            const GPointer<apt::CIH> arm = m_Selector->childAtDepth(side == 0 ? LeftArmDepth : RightArmDepth);
            if (!arm)
            {
                return;
            }
            m_ArmBounds[side] = frame.Geometry.localBounds(arm);
            if (!m_ArmBounds[side].valid())
            {
                return;
            }
        }
        // The selector's space on the stage, which only scales and moves it.
        float origin = 0.f;
        float scale = 1.f;
        GPointer<apt::CIH> node = m_Selector;
        for (std::uint32_t count = 0; node && count < MostParents; ++count, node = node->Parent)
        {
            const apt::Matrix& m = node->Matrix;
            if (m.B != 0.f || m.C != 0.f || m.A <= 0.f)
            {
                return;
            }
            origin = m.A * origin + (node == m_Selector ? m_RowOrigin.value_or(m.X) : m.X);
            scale *= m.A;
        }
        const float inset = ClipGeometry::stageInset();
        const float outerLeft = open[LeftArm].X + m_ArmBounds[0].Left * open[LeftArm].A;
        const float outerRight = open[RightArm].X + m_ArmBounds[1].Right * open[RightArm].A;
        const bool openLeft = origin + outerLeft * scale <= 0.f;
        const bool openRight = origin + outerRight * scale >= StageWidth;
        if (openLeft == openRight)
        {
            return;
        }
        const float leftEdge = (-inset - origin) / scale;
        const float rightEdge = (StageWidth + inset - origin) / scale;
        m_Left = openLeft ? std::min(left, leftEdge + outerRight - right) : left;
        m_Right = openRight ? std::max(right, rightEdge - (left - outerLeft)) : right;
        const float stretch = (m_Right - m_Left) / (right - left);
        const auto map = [&](float x)
        {
            return m_Left + (x - left) * stretch;
        };
        const Pose& pose = m_Poses[m_Selector->sprite()->Frame];
        for (GPointer<apt::CIH> part = m_Selector->firstChild(); part; part = part->Next)
        {
            const std::int32_t layer = part->depth();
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
                const apt::Bounds& bounds = m_ArmBounds[index - LeftArm];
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
        m_Fitted = true;
    }

    float SelectorLayout::rightEdge(GPointer<apt::CIH> selector) const noexcept
    {
        if (!selector || selector != m_Selector || m_Poses.empty())
        {
            return 0.f;
        }
        return m_Fitted ? m_Right : m_Poses[OpenFrame][RightTick].X;
    }

    void SelectorLayout::measure(GPointer<apt::CIH> selector, float& left, float& right) const noexcept
    {
        if (m_Fitted && selector == m_Selector)
        {
            left = m_Left;
            right = m_Right;
        }
    }
}
