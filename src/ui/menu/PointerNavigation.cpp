#include "PointerNavigation.hpp"
#include "ui/animation/PreviewStage.hpp"
#include "ui/flash/MovieScript.hpp"
#include <algorithm>
#include <blackout/FlashClip.hpp>
#include <utility>

namespace ui
{
    using namespace blackout::menu;

    namespace
    {
        bool isClip(std::uint32_t object)
        {
            using namespace blackout::movie;
            const auto type = clipType(ClipHandle(object));
            return type >= FirstClipType && type <= MovieType;
        }

        bool contains(const blackout::MenuFrame& frame, std::uint32_t clip, float x, float y, float pad = 0.f, float* across = nullptr)
        {
            float box[4];
            if (!isClip(clip) || !frame.stageBounds(clip, box))
                return false;
            // the pointer is over the menu as drawn, which the preview moves over
            const float moved = PreviewStage::instance().offset(clip);
            box[0] += moved;
            box[2] += moved;
            if (across)
                *across = (x - box[0]) / std::max(box[2] - box[0], 1.f);
            return x >= box[0] - pad && x <= box[2] + pad && y >= box[1] - pad && y <= box[3] + pad;
        }

        constexpr float s_ChoiceMargin = 6.f;

        std::uint32_t valueAt(const blackout::MovieInputFrame& frame, std::uint32_t choices, float x, float y)
        {
            FocusGraph graph(frame, frame.Frame.member(choices, "mActive"), FocusGraph::Links::Values);
            for (const auto& node : graph.nodes())
                if (contains(frame.Frame, frame.find(node.Members, "movieClip"), x, y, s_ChoiceMargin))
                    return node.Object;
            return 0;
        }

        Command drag(const blackout::MovieInputFrame& frame, std::uint32_t row, float x, float y)
        {
            const auto slider = frame.members(frame.find(row, "mChoiceList"));
            const auto value = frame.find(slider, "mValue");
            const float step = MovieScript::number(frame.find(slider, "mChange"));
            float across{};
            if (!value || !(step > 0) || !contains(frame.Frame, frame.find(slider, "mMovieClip"), x, y, 0.f, &across))
                return None;
            const float offset = across * 100.f - MovieScript::number(value);
            if (offset >= step * .5f)
                return Right;
            return offset <= -step * .5f ? Left : None;
        }
    }

    PointerNavigation::Target PointerNavigation::hit(const blackout::MovieInputFrame& frame, const FocusGraph& buttons, float x, float y, bool click)
    {
        bool clips{};
        for (const auto& row : buttons.nodes())
        {
            const auto clip = frame.find(row.Members, "movieClip");
            const auto choices = frame.find(row.Members, "mChoiceList");
            const auto table = frame.members(choices);
            clips |= isClip(clip);
            if (auto value = valueAt(frame, choices, x, y))
                return { row.Object, choices, click ? value : 0 };
            if (contains(frame.Frame, frame.find(table, "mLeftAnimation"), x, y, s_ChoiceMargin))
                return { row.Object, 0, 0, click ? Left : None };
            if (contains(frame.Frame, frame.find(table, "mRightAnimation"), x, y, s_ChoiceMargin))
                return { row.Object, 0, 0, click ? Right : None };
            if (contains(frame.Frame, frame.find(table, "mMovieClip"), x, y))
                return { row.Object };
            if (contains(frame.Frame, clip, x, y))
                return { row.Object, 0, 0, click && !choices ? Confirm : None };
        }
        if (click)
        {
            const auto focus = buttons.nodes().front().Object;
            const auto map = frame.Frame.member(frame.Frame.Root, "MyMap");
            if (auto value = valueAt(frame, map, x, y))
                return { focus, map, value };
            if (!clips)
                return { focus, 0, 0, Confirm };
        }
        return {};
    }

    Command PointerNavigation::advance(const blackout::MovieInputFrame& frame, const FocusGraph& buttons)
    {
        if (auto row = buttons.find(m_Target.Button))
        {
            if (row->Step != None)
                return row->Step;
            if (m_Target.Value)
            {
                FocusGraph values(frame, frame.Frame.member(m_Target.Choices, "mActive"), FocusGraph::Links::Values);
                if (auto value = values.find(m_Target.Value); value && value->Step != None)
                    return value->Step;
            }
            return std::exchange(m_Target, {}).Action;
        }
        m_Target = {};
        return None;
    }

    void PointerNavigation::reset()
    {
        m_List = 0;
        m_Target = {};
    }

    Command PointerNavigation::update(const blackout::MovieInputFrame& frame, float x, float y, bool down, bool click, int wheel, bool padActive)
    {
        const bool moved = x != m_PreviousX || y != m_PreviousY;
        m_PreviousX = x;
        m_PreviousY = y;
        if (padActive)
        {
            reset();
            return None;
        }
        if (!moved && !down && !m_Target.Button && !wheel)
            return None;
        auto list = frame.Frame.member(frame.Frame.Root, "MyMenu");
        auto focus = frame.Frame.member(list, "mFocusButton");
        if (!focus)
        {
            reset();
            return None;
        }
        if (m_List != list)
            m_Target = {};
        m_List = list;
        if (moved || down || m_Target.Button)
        {
            FocusGraph buttons(frame, focus, FocusGraph::Links::Buttons);
            if (moved || click)
            {
                auto target = hit(frame, buttons, x, y, click);
                if (click || target.Button != m_Target.Button)
                    m_Target = target;
            }
            if (auto command = advance(frame, buttons); command != None)
                return command;
            if (down)
                if (auto command = drag(frame, buttons.nodes().front().Members, x, y); command != None)
                    return command;
        }
        if (wheel)
            return wheel > 0 ? Up : Down;
        return None;
    }
}
