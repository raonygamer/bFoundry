#include "MenuAnimation.hpp"
#include "../menu/ControlSetup.hpp"
#include "../menu/FullscreenScenes.hpp"
#include "../menu/OptionScenes.hpp"
#include "../menu/RootOptions.hpp"
#include "../menu/SetupValues.hpp"
#include "SelectorLayout.hpp"
#include <algorithm>
#include <blackout/FlashClip.hpp>
#include <blackout/MenuLayoutPass.hpp>

namespace ui
{
    bool MenuAnimation::s_PendingLayout{};

    void MenuAnimation::invalidateLayout()
    {
        s_PendingLayout = true;
    }

    bool MenuAnimation::publish(const blackout::ModAPI& api)
    {
        static MenuAnimation s_Animation;
        static constexpr blackout::MenuFrameProvider s_Provider{ [](const blackout::MenuFrame& frame, const blackout::MenuRowLayout& rows)
        {
            s_Animation.layout(frame, rows);
        } };
        static constexpr blackout::MenuLayoutPass s_Display{ []
        {
            return s_PendingLayout;
        }, [](const blackout::MenuFrame& frame)
        {
            s_PendingLayout = false;
            RootOptions::commit(frame);
            SetupValues::layout(frame);
            OptionScenes::commit(frame);
        } };
        return api.publishService(blackout::MenuFrameService, &s_Provider) && api.publishService(blackout::MenuLayoutPassService, &s_Display);
    }

    void MenuAnimation::collectButtons(const blackout::MenuFrame& frame, ClipHandle holder)
    {
        m_Buttons.clear();
        if (auto focus = frame.member(frame.member(frame.Root, "MyMenu"), "mFocusButton"))
            m_Buttons.push_back(focus);
        for (std::size_t i = 0; i < m_Buttons.size(); ++i)
        {
            const auto button = m_Buttons[i];
            ClipHandle clip(frame.member(button, "movieClip"));
            if (clipType(clip) >= blackout::movie::FirstClipType && clipType(clip) <= blackout::movie::MovieType && clip->Parent == holder && (clip->Flags & blackout::movie::ShownFlag) && std::ranges::find(m_Rows, clip) == m_Rows.end())
                m_Rows.push_back(clip);
            for (auto key : { "buttonDown", "buttonUp", "buttonLeft", "buttonRight" })
                if (auto next = frame.member(button, key); next && std::ranges::find(m_Buttons, next) == m_Buttons.end())
                    m_Buttons.push_back(next);
        }
        std::ranges::stable_sort(m_Rows, {}, [](ClipHandle row)
        {
            return row->Transform.Y;
        });
    }

    void MenuAnimation::layout(const blackout::MenuFrame& frame, const blackout::MenuRowLayout& layout)
    {
        if (!FullscreenScenes::active())
        {
            const auto metrics = OptionScenes::fontMetrics();
            SelectorLayout::place(frame, metrics ? metrics->horizontalInset() : 0.f);
        }
        ControlSetup::layout(frame);
        SetupValues::layout(frame);
        if (OptionScenes::layout(frame, m_Reveal) || RootOptions::layout(frame, m_Reveal))
            return;
        m_Rows.clear();
        ClipHandle holder(layout.Holder ? layout.Holder : frame.member(frame.Main, "TextAnim"));
        if (!holder)
            holder = ClipHandle(frame.Main);
        if (layout.Rows)
        {
            for (std::size_t i = 0; i < layout.Count; ++i)
                if (layout.Rows[i])
                    m_Rows.emplace_back(layout.Rows[i]);
        }
        else
            collectButtons(frame, holder);
        m_Reveal.update(frame, holder, holder.address() != frame.Main, m_Rows, layout.FlashDepth, layout.Width, layout.StageSpace, layout.Ordered);
    }
}
