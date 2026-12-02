#include "SelectorLayout.hpp"
#include "DisplayClip.hpp"
#include <algorithm>
#include <cmath>

namespace ui
{
    using namespace blackout::movie;

    namespace
    {
        constexpr unsigned s_OpenFrame = 9;

        enum Part : unsigned
        {
            Box,
            LeftArm,
            RightArm,
            RightTick,
            LeftTick,
            Scan
        };
    }

    SelectorLayout SelectorLayout::s_Instance;

    void SelectorLayout::bind(Clip selector, Clip anchor)
    {
        m_RowOrigin.reset();
        // The pause timeline slides individual children inside Main. Its first frame
        // with a page action is the interactive pose, before the outgoing sequence.
        // Measure the row there so its two columns travel together on both slides.
        if (anchor && selector && anchor->Parent == selector->Parent)
        {
            const auto page = character(anchor->Parent);
            std::optional<float> rowX;
            for (unsigned i = 0; page && page->Frames && i < page->Count; ++i)
            {
                const auto& frame = page->Frames[i];
                bool action = false;
                for (unsigned j = 0; frame.Commands && j < frame.Count; ++j)
                {
                    const auto command = frame.Commands[j];
                    if (!command)
                        continue;
                    if (command->Type == 1)
                        action = true;
                    else if (command->Type == 3 && (command->Flags & 4) && command->Depth == static_cast<unsigned>(depth(anchor)))
                        rowX = command->Transform.X;
                }
                if (action && rowX)
                {
                    m_RowOrigin = rowX;
                    break;
                }
            }
        }
        m_Selector = selector;
        m_Character = character(selector);
        m_Poses.clear();
        m_ArmBounds = {};
        if (!m_Character || m_Character->Count <= s_OpenFrame)
            return;
        m_Poses.resize(m_Character->Count);
        for (unsigned i = 0; i < m_Poses.size(); ++i)
        {
            auto& pose = m_Poses[i];
            if (i)
                pose = m_Poses[i - 1];
            const auto& native = m_Character->Frames[i];
            for (unsigned j = 0; native.Commands && j < native.Count; ++j)
            {
                const auto cmd = native.Commands[j];
                if (cmd && cmd->Type == 3 && (cmd->Flags & 4) && cmd->Depth <= 11 && cmd->Depth % 2)
                    pose[cmd->Depth / 2] = cmd->Transform;
            }
        }
    }

    void SelectorLayout::place(const blackout::MenuFrame& frame, float inset)
    {
        auto& self = s_Instance;
        Clip selector(frame.member(frame.Main, "ButtonSelector"));
        if (selector != self.m_Selector || character(selector) != self.m_Character)
            self.bind(selector, Clip(frame.member(frame.Main, "ToggleCrouch")));
        self.m_Fitted = false;
        if (!self.m_Poses.empty() && selector->Data->Frame < self.m_Poses.size())
            self.fit(frame, inset);
    }

    void SelectorLayout::fit(const blackout::MenuFrame& frame, float inset)
    {
        const auto& open = m_Poses[s_OpenFrame];
        const float left = open[LeftTick].X, right = open[RightTick].X;
        if (right <= left)
            return;
        for (unsigned i = 0; i < 2; ++i)
        {
            if (m_ArmBounds[i].valid())
                continue;
            auto clip = childAtDepth(m_Selector, i ? 5 : 3);
            if (!clip)
                return;
            auto saved = clip->Transform;
            clip->Transform = { 1, 0, 0, 1, 0, 0 };
            m_ArmBounds[i] = frame.parentBounds(clip.address());
            clip->Transform = saved;
            if (!m_ArmBounds[i].valid())
                return;
        }
        float origin = 0, scale = 1;
        for (auto node = m_Selector; node; node = node->Parent)
        {
            const auto& m = node->Transform;
            if (m.B != 0 || m.C != 0 || m.A <= 0)
                return;
            origin = m.A * origin + (node == m_Selector ? m_RowOrigin.value_or(m.X) : m.X);
            scale *= m.A;
        }
        const float outerLeft = open[LeftArm].X + m_ArmBounds[0].Left * open[LeftArm].A;
        const float outerRight = open[RightArm].X + m_ArmBounds[1].Right * open[RightArm].A;
        const bool openLeft = origin + outerLeft * scale <= 0.f, openRight = origin + outerRight * scale >= 640.f;
        if (openLeft == openRight)
            return;
        m_Left = openLeft ? std::min(left, (-inset - origin) / scale + outerRight - right) : left;
        m_Right = openRight ? std::max(right, (640.f + inset - origin) / scale - (left - outerLeft)) : right;
        const float stretch = (m_Right - m_Left) / (right - left);
        const auto map = [&](float x)
        {
            return m_Left + (x - left) * stretch;
        };
        const auto& pose = m_Poses[m_Selector->Data->Frame];
        for (auto part = firstChild(m_Selector); part; part = part->Next)
        {
            const int layer = depth(part);
            if (layer < 1 || layer > 11 || !(layer % 2))
                continue;
            const int index = layer / 2;
            auto& m = part->Transform;
            const auto& authored = pose[index];
            if (index == LeftArm || index == RightArm)
            {
                const bool nearLeft = index == LeftArm;
                const auto& bounds = m_ArmBounds[index - LeftArm];
                const float tick = pose[nearLeft ? LeftTick : RightTick].X;
                const float outer = authored.X + (nearLeft ? bounds.Left : bounds.Right) * authored.A;
                const float moved = map(tick);
                // Preserve the rail junction on the bounded side. The other arm reaches the viewport edge.
                const float end = nearLeft && openLeft ? std::min(outer, (-inset - origin) / scale) : !nearLeft && openRight ? std::max(outer, (640.f + inset - origin) / scale)
                                                                                                                             : outer;
                if (std::abs(outer - tick) < .001f || (std::abs(moved - tick) < .001f && end == outer))
                    continue;
                const float factor = (end - moved) / (outer - tick);
                m.A = authored.A * factor;
                m.X = moved + (authored.X - tick) * factor;
            }
            else
            {
                m.X = map(authored.X);
                if (index == Box || index == Scan)
                    m.A = authored.A * stretch;
            }
        }
        m_Fitted = true;
    }

    float SelectorLayout::rightEdge(Clip selector)
    {
        if (!selector || selector != s_Instance.m_Selector || s_Instance.m_Poses.empty())
            return 0.f;
        return s_Instance.m_Fitted ? s_Instance.m_Right : s_Instance.m_Poses[s_OpenFrame][RightTick].X;
    }

    void SelectorLayout::measure(Clip selector, float& left, float& right)
    {
        if (s_Instance.m_Fitted && selector == s_Instance.m_Selector)
        {
            left = s_Instance.m_Left;
            right = s_Instance.m_Right;
        }
    }
}
