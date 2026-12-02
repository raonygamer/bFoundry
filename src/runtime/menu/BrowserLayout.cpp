#include "BrowserView.hpp"
#include <bit>
#include <blackout/SelectionBox.hpp>
#include <blackout/StageLayout.hpp>

namespace runtime
{
    using namespace blackout::movie;

    void BrowserView::prepareBackdrop(const blackout::MenuFrame& frame, const blackout::NativeStage& stage)
    {
        if (!m_Backdrop || m_Measured)
            return;
        stage.place(m_Backdrop.address(), 0, 0, 1);
        m_Measured = frame.stageBounds(m_Backdrop.address(), m_Bounds, true) && m_Bounds[2] > m_Bounds[0] && m_Bounds[3] > m_Bounds[1];
    }

    void BrowserView::layout(const blackout::MenuFrame& frame, blackout::MenuRowLayout& rows, const blackout::NativeStage& stage, float inset, bool dialog, std::size_t detailOffset)
    {
        if (frame.Main != m_Main.address())
            return;
        const auto focus = frame.member(frame.member(frame.Root, "MyMenu"), "mFocusButton");
        const blackout::StageLayout page(stage, m_Anchor.address(), false, focus, m_Selector.address());
        prepareBackdrop(frame, stage);
        page.cover(m_Backdrop.address(), m_Bounds, 640.f + 2 * inset, 480.f, 320.f, 240.f);
        const float left = 40.f - inset;
        constexpr float right = 300.f;
        for (std::size_t i = 0; i < m_Count; ++i)
        {
            const float y = 108.f + 27.f * i;
            page.place(m_Handles[i], left, y);
            page.place(m_Values[i].Handle.address(), right - 80.f, y, .78f);
            stage.tint(m_Values[i].Handle.address(), .79f, .93f, .88f);
        }
        page.place(field(Title), left, 31, 1.45f);
        stage.tint(field(Title), .78f, .9f, .83f);
        for (std::size_t i = 0; i < DetailCount; ++i)
        {
            const auto clip = m_Fields[Detail + i].Handle.address();
            const bool heading = !detailOffset && !i;
            page.place(clip, right, 108.f + 20 * i, heading ? 1.f : .82f);
            if (heading)
                stage.tint(clip, .88f, .96f, .86f);
            else if (!dialog && detailOffset + i == 2)
                stage.tint(clip, .76f, .87f, .94f);
        }
        constexpr float legendX = right + 25.f;
        page.place(field(Toggle), legendX, 336);
        page.place(field(Confirm), legendX, 393, .9f);
        page.place(field(Back), legendX, 421, .9f);
        page.place(field(Select), legendX, 365, .9f);
        page.place(field(Import), left + 25, 393, .9f);
        page.place(field(Warning), left, 454, .75f);
        stage.tint(field(Warning), 2.3f, 1.55f, .3f);
        page.place(field(Message), left, 420, .75f);
        page.place(field(Restart), legendX, 454, .9f);
        page.place(field(Cancel), right, 305);
        page.place(field(Accept), right, 332);
        const float width = slot(focus) < m_Count ? right - left - 18.f : 160.f;
        blackout::SelectionBox::fit(frame, m_Selector, -5.f, width + 5.f);
        if (m_Title)
        {
            m_Holder->Colours[0] = std::bit_cast<std::uint32_t>(1.f);
            for (auto part = firstChild(m_Holder); part; part = part->Next)
                if (!retained(part))
                    showClip(part, false);
            rows = { m_Holder.address(), m_Handles.data(), m_Count, 9, (right - left - 13.f) / 250.f, true };
        }
    }
}
