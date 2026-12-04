#include "PreviewStage.hpp"
#include "../flash/StageGeometry.hpp"
#include "preview/Preview.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace ui
{
    using namespace blackout::movie;

    namespace
    {
        constexpr float s_Seconds = 0.35f;
        constexpr float s_StageWidth = 640;
        // the opening once open, as fractions of the view's width
        constexpr float s_WindowLeft = 0.045f, s_WindowRight = 0.53f;
        constexpr int s_LeftCurtainDepth = 1;
        constexpr char s_Selector[] = "ButtonSelector";
        // the selector's parts by depth; its box and the sweep over it span the two ticks
        constexpr int s_Box = 1, s_LeftArm = 3, s_RightTick = 7, s_LeftTick = 9, s_Sweep = 11;
        // the curtains' translucent sheets, told from their solid rails by alpha, and how solid they become
        constexpr float s_SheetFrom = 0.5f, s_SheetTo = 0.98f, s_Darkened = 0.97f;
    }

    PreviewStage& PreviewStage::instance()
    {
        static PreviewStage s_Stage;
        return s_Stage;
    }

    void PreviewStage::clear()
    {
        m_Wanted = false;
        m_Main = 0;
        m_Values.clear();
        m_Time = 0;
        preview::Preview::hide();
    }

    void PreviewStage::bind(const blackout::MenuFrame& frame, int curtainDepth, std::uint32_t holder, std::vector<std::uint32_t> values)
    {
        const ClipHandle main(frame.Main);
        const auto left = childAtDepth(main, s_LeftCurtainDepth), right = childAtDepth(main, curtainDepth);
        float first[4]{}, second[4]{};
        if (!left || !right)
        {
            m_Main = 0;
            return;
        }
        // asked of hidden curtains too, which have bounds all the same
        frame.stageBounds(left.address(), first, true);
        frame.stageBounds(right.address(), second, true);
        if (!(first[2] > first[0] && second[2] > second[0]))
        {
            m_Main = 0;
            return;
        }
        m_Main = frame.Main;
        m_Holder = holder;
        m_Values = std::move(values);
        m_CurtainDepth = curtainDepth;
        m_Inset = StageGeometry::horizontalInset();
        const float width = s_StageWidth + 2 * m_Inset;
        m_Left = first[2];
        m_Right = second[0];
        m_OpenLeft = std::min(m_Left, s_WindowLeft * width - m_Inset);
        m_OpenRight = std::max(m_Right, s_WindowRight * width - m_Inset);
    }

    float PreviewStage::openness() const
    {
        return m_Time * m_Time * (3 - 2 * m_Time);
    }

    void PreviewStage::present(const blackout::MenuDraw& draw)
    {
        const auto now = Clock::now();
        const float seconds = std::min(std::chrono::duration<float>(now - m_Last).count(), 0.1f);
        m_Last = now;
        m_Time = std::clamp(m_Time + (m_Wanted ? seconds : -seconds) / s_Seconds, 0.f, 1.f);
        if (!m_Main || (!m_Wanted && m_Time <= 0))
            return;
        // the page may have been rebuilt since the last step, so its clip is looked for among the live ones
        ClipHandle main;
        for (auto child = firstChild(ClipHandle(draw.Root)); child && !main; child = child->Next)
            if (child.address() == m_Main)
                main = child;
        if (!main || !(main->Transform.A > 0 && main->Transform.D > 0))
            return;
        const float open = openness();
        arrange(main, open);
        const float width = s_StageWidth + 2 * m_Inset;
        const auto across = [&](float x)
        {
            return (x + m_Inset) / width;
        };
        preview::Preview::show({ across(std::lerp(m_Left, m_OpenLeft, open)), across(std::lerp(m_Right, m_OpenRight, open)), across(m_OpenLeft), across(m_OpenRight), open, m_WorldBehind });
    }

    bool PreviewStage::stays(std::uint32_t clip) const
    {
        return std::ranges::find(m_Values, clip) != m_Values.end();
    }

    void PreviewStage::arrange(ClipHandle main, float open)
    {
        const auto scale = main->Transform.A;
        // the page beside the opening goes where the right curtain goes
        const float slide = (m_OpenRight - m_Right) * open / scale;
        for (auto child = firstChild(main); child; child = child->Next)
        {
            const int layer = depth(child);
            if (layer == s_LeftCurtainDepth)
            {
                move(child, (m_OpenLeft - m_Left) * open / scale);
                darken(child, open);
            }
            else if (layer == m_CurtainDepth)
            {
                move(child, slide);
                darken(child, open);
            }
            else if (named(child) && !std::strcmp(child->Name->Text, s_Selector))
                narrow(child, slide);
            else if (child.address() == m_Holder && child->Transform.A > 0)
            {
                for (auto row = firstChild(child); row; row = row->Next)
                    if (!stays(row.address()))
                        move(row, slide / child->Transform.A);
            }
            else if (!stays(child.address()))
                move(child, slide);
        }
    }

    void PreviewStage::move(ClipHandle clip, float distance)
    {
        keep(clip);
        clip->Transform.X += distance;
    }

    // the left side moves over and the right side stays by the values
    void PreviewStage::narrow(ClipHandle selector, float distance)
    {
        const auto left = childAtDepth(selector, s_LeftTick), right = childAtDepth(selector, s_RightTick);
        if (!left || !right || !(selector->Transform.A > 0))
            return;
        const float start = left->Transform.X, end = right->Transform.X, own = distance / selector->Transform.A;
        if (!(end - start > own))
            return;
        const float squeeze = (end - start - own) / (end - start);
        for (auto part = firstChild(selector); part; part = part->Next)
        {
            const int layer = depth(part);
            if (layer == s_LeftArm || layer == s_LeftTick)
                move(part, own);
            else if (layer == s_Box || layer == s_Sweep)
            {
                keep(part);
                auto& m = part->Transform;
                m.X = start + own + (m.X - start) * squeeze;
                m.A *= squeeze;
            }
        }
    }

    void PreviewStage::darken(ClipHandle curtain, float open)
    {
        for (auto child = firstChild(curtain); child; child = child->Next)
        {
            const float alpha = std::bit_cast<float>(child->Colours[0]);
            if (!(alpha > s_SheetFrom && alpha < s_SheetTo))
                continue;
            keep(child);
            child->Colours[0] = std::bit_cast<std::uint32_t>(std::lerp(alpha, std::max(alpha, s_Darkened), open));
        }
    }

    void PreviewStage::keep(ClipHandle clip)
    {
        m_Changes.push_back({ clip, clip->Transform, clip->Colours[0] });
    }

    void PreviewStage::restore()
    {
        for (const auto& change : m_Changes)
        {
            change.Clip->Transform = change.Transform;
            change.Clip->Colours[0] = change.Alpha;
        }
        m_Changes.clear();
    }

    float PreviewStage::offset(std::uint32_t clip) const
    {
        if (!m_Main)
            return 0;
        ClipHandle node(clip);
        for (unsigned level = 0; node && level < 32; ++level, node = node->Parent)
        {
            if (stays(node.address()))
                return 0;
            if (node->Parent.address() != m_Main)
                continue;
            const int layer = depth(node);
            return layer == s_LeftCurtainDepth || layer == m_CurtainDepth ? 0.f : (m_OpenRight - m_Right) * openness();
        }
        return 0;
    }
}
