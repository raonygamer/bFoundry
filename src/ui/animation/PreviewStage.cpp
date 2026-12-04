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
        constexpr char s_Main[] = "Main", s_Selector[] = "ButtonSelector";
        // the selector's parts by depth; its box and the sweep over it span the two ticks
        constexpr int s_Box = 1, s_LeftArm = 3, s_RightTick = 7, s_LeftTick = 9, s_Sweep = 11;
        // how long the curtains stand before that place counts as their rest; the menu's own overshoot pauses for less
        constexpr float s_Resting = 0.5f;
        // once the preview is gone, how long a page stands at rest before its curtains are its own again, and the
        // longest they are held for it
        constexpr float s_Arrived = 0.15f, s_Longest = 2.5f;
        // in stage units
        constexpr float s_Still = 0.05f, s_AtRest = 0.5f;
        // the curtains' translucent sheets, told from their solid rails by alpha, and how solid they become
        constexpr float s_SheetFrom = 0.5f, s_SheetTo = 0.98f, s_Darkened = 0.97f;

        bool sheet(ClipHandle clip)
        {
            const float alpha = std::bit_cast<float>(clip->Colours[0]);
            return alpha > s_SheetFrom && alpha < s_SheetTo;
        }

        bool sheeted(ClipHandle curtain)
        {
            for (auto child = firstChild(curtain); child; child = child->Next)
                if (sheet(child))
                    return true;
            return false;
        }
    }

    PreviewStage& PreviewStage::instance()
    {
        static PreviewStage s_Stage;
        return s_Stage;
    }

    bool PreviewStage::Curtains::closeTo(const Curtains& other, float within) const
    {
        return std::abs(Left - other.Left) <= within && std::abs(Right - other.Right) <= within;
    }

    void PreviewStage::clear()
    {
        m_Wanted = m_Held = false;
        m_Main = 0;
        m_Values.clear();
        m_Time = m_Shift = 0;
        preview::Preview::hide();
    }

    void PreviewStage::bind(const blackout::MenuFrame& frame, int curtainDepth, std::uint32_t holder, std::vector<std::uint32_t> values)
    {
        const ClipHandle main(frame.Main);
        // the right curtain is the other clip of the page with translucent sheets
        for (auto child = firstChild(main); child && !curtainDepth; child = child->Next)
            if (depth(child) != s_LeftCurtainDepth && sheeted(child))
                curtainDepth = depth(child);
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
        // another layout's curtains are not held where these rest
        if (m_CurtainDepth != curtainDepth)
            m_Held = false;
        m_Main = frame.Main;
        m_Holder = holder;
        m_Values = std::move(values);
        m_CurtainDepth = curtainDepth;
        m_Inset = StageGeometry::horizontalInset();
        m_LeftEdge = first[2] - left->Transform.X * main->Transform.A;
        m_RightEdge = second[0] - right->Transform.X * main->Transform.A;
    }

    const PreviewStage::Curtains* PreviewStage::rest() const
    {
        const auto found = m_Rests.find(m_CurtainDepth);
        return found == m_Rests.end() ? nullptr : &found->second;
    }

    float PreviewStage::openness() const
    {
        return m_Time * m_Time * (3 - 2 * m_Time);
    }

    PreviewStage::Page PreviewStage::find(ClipHandle root) const
    {
        // the page may have been rebuilt since the last step, so its clip is looked for among the live ones
        Page rebuilt;
        for (auto child = firstChild(root); child; child = child->Next)
        {
            const bool bound = child.address() == m_Main;
            if (!bound && !(m_Held && named(child) && !std::strcmp(child->Name->Text, s_Main)))
                continue;
            const Page page{ child, childAtDepth(child, s_LeftCurtainDepth), childAtDepth(child, m_CurtainDepth) };
            if (!page.Left || !page.Right || !(child->Transform.A > 0 && child->Transform.D > 0))
                continue;
            if (bound)
                return page;
            if (sheeted(page.Left) && sheeted(page.Right))
                rebuilt = page;
        }
        return rebuilt;
    }

    void PreviewStage::hold(const Curtains& pose, bool bound, float seconds)
    {
        m_Still = pose.closeTo(m_Seen, s_Still) ? m_Still + seconds : 0;
        m_Seen = pose;
        m_Unwanted = m_Wanted || m_Time > 0 ? 0 : m_Unwanted + seconds;
        // a page standing still is at its rest, with or without the window: the menu's own overshoot pauses for less
        if (bound && m_Still >= s_Resting)
            m_Rests[m_CurtainDepth] = pose;
        if (m_Wanted)
            m_Held = rest() != nullptr;
        else if (m_Held && !(m_Time > 0))
            m_Held = !(bound && m_Still >= s_Arrived && pose.closeTo(*rest(), s_AtRest)) && m_Unwanted < s_Longest;
    }

    void PreviewStage::present(const blackout::MenuDraw& draw)
    {
        if (!m_Main)
            return;
        const auto page = find(ClipHandle(draw.Root));
        if (!page.Main)
        {
            // gone before the window closed over it
            if (!m_Wanted)
                clear();
            return;
        }
        const auto now = Clock::now();
        const float seconds = std::min(std::chrono::duration<float>(now - m_Last).count(), 0.1f);
        m_Last = now;
        m_Time = std::clamp(m_Time + (m_Wanted ? seconds : -seconds) / s_Seconds, 0.f, 1.f);
        const Curtains pose{ page.Left->Transform.X, page.Right->Transform.X };
        hold(pose, page.Main.address() == m_Main, seconds);
        const bool shown = showing();
        m_Shift = 0;
        if (!shown)
            preview::Preview::hide();
        if (!shown && !m_Held)
            return;
        const auto* rested = rest();
        const Curtains base = m_Held ? *rested : pose;
        const float scale = page.Main->Transform.A, width = s_StageWidth + 2 * m_Inset;
        const float left = m_LeftEdge + base.Left * scale, right = m_RightEdge + base.Right * scale;
        // open, the curtains stand at the window's edges whatever the page's own do, so while pages change under the
        // window only the options slide
        const float openLeft = s_WindowLeft * width - m_Inset, openRight = s_WindowRight * width - m_Inset;
        const float open = openness();
        // the options move over by as much as their page's curtain at rest is short of the window, and keep their own
        // slide; they stop short of the window where the menu's own slide would overshoot into it. A layout not yet
        // seen at rest keeps its options out of the window
        if (rested)
        {
            m_Shift = (openRight - (m_RightEdge + rested->Right * scale)) * open;
            m_Shift += std::max(0.f, rested->Right - pose.Right) * scale * (m_Held ? 1.f : open);
        }
        else
            m_Shift = std::max(0.f, openRight - right) * open;
        arrange(page, { base.Left + (openLeft - left) * open / scale, base.Right + (openRight - right) * open / scale }, open);
        if (!shown)
            return;
        const auto across = [&](float x)
        {
            return (x + m_Inset) / width;
        };
        preview::Preview::show({ across(std::lerp(left, openLeft, open)), across(std::lerp(right, openRight, open)), across(openLeft), across(openRight), open, m_WorldBehind });
    }

    bool PreviewStage::stays(std::uint32_t clip) const
    {
        return std::ranges::find(m_Values, clip) != m_Values.end();
    }

    void PreviewStage::arrange(const Page& page, const Curtains& curtains, float open)
    {
        const auto main = page.Main;
        const float slide = m_Shift / main->Transform.A;
        for (auto child = firstChild(main); child; child = child->Next)
        {
            if (child == page.Left || child == page.Right)
            {
                move(child, (child == page.Left ? curtains.Left : curtains.Right) - child->Transform.X);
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
            if (!sheet(child))
                continue;
            const float alpha = std::bit_cast<float>(child->Colours[0]);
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
            return layer == s_LeftCurtainDepth || layer == m_CurtainDepth ? 0.f : m_Shift;
        }
        return 0;
    }
}
