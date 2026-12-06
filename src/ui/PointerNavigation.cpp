#include <blackout/ui/PointerNavigation.hpp>

#include <blackout/ui/ClipGeometry.hpp>
#include <blackout/ui/MenuScript.hpp>

#include <algorithm>
#include <utility>

namespace blackout::ui
{
    using fixes::layout::MenuInput;

    namespace
    {
        // How far around a value or an arrow the pointer still reaches it.
        constexpr float ChoiceMargin = 6.f;

        bool contains(ClipGeometry& geometry, const PointerNavigation::DrawnOffset& drawn, GPointer<apt::CIH> clip, float x, float y, float pad = 0.f, float* across = nullptr)
        {
            std::optional<apt::Bounds> box = clip ? geometry.stageBounds(clip) : std::nullopt;
            if (!box)
            {
                return false;
            }
            // The pointer is over the menu as drawn, which the window over the paused world
            // moves over.
            if (drawn)
            {
                const float moved = drawn(clip);
                box->Left += moved;
                box->Right += moved;
            }
            if (across)
            {
                *across = (x - box->Left) / std::max(box->Right - box->Left, 1.f);
            }
            return x >= box->Left - pad && x <= box->Right + pad && y >= box->Top - pad && y <= box->Bottom + pad;
        }

        GPointer<apt::Value> valueAt(ClipGeometry& geometry, const PointerNavigation::DrawnOffset& drawn, GPointer<apt::Value> choices, float x, float y)
        {
            const FocusGraph graph(MenuScript::member(choices, "mActive"), FocusGraph::Links::Values);
            for (const FocusGraph::Node& node : graph.nodes())
            {
                if (contains(geometry, drawn, MenuScript::clip(node.Object, "movieClip"), x, y, ChoiceMargin))
                {
                    return node.Object;
                }
            }
            return nullptr;
        }

        // A slider held: the step towards where the pointer is along it.
        MenuInput drag(ClipGeometry& geometry, const PointerNavigation::DrawnOffset& drawn, GPointer<apt::Value> row, float x, float y)
        {
            const GPointer<apt::Value> slider = MenuScript::member(row, "mChoiceList");
            const GPointer<apt::Value> value = MenuScript::member(slider, "mValue");
            const float step = static_cast<float>(apt::number(MenuScript::member(slider, "mChange")).value_or(0.));
            float across = 0.f;
            if (!value || !(step > 0.f) || !contains(geometry, drawn, MenuScript::clip(slider, "mMovieClip"), x, y, 0.f, &across))
            {
                return MenuInput::None;
            }
            const float offset = across * 100.f - static_cast<float>(apt::number(value).value_or(0.));
            if (offset >= step * .5f)
            {
                return MenuInput::Right;
            }
            return offset <= -step * .5f ? MenuInput::Left : MenuInput::None;
        }
    }

    PointerNavigation::Target PointerNavigation::hit(ClipGeometry& geometry, const PointerNavigation::DrawnOffset& drawn, const FocusGraph& buttons, float x, float y, bool click)
    {
        bool clips = false;
        for (const FocusGraph::Node& row : buttons.nodes())
        {
            const GPointer<apt::CIH> clip = MenuScript::clip(row.Object, "movieClip");
            const GPointer<apt::Value> choices = MenuScript::member(row.Object, "mChoiceList");
            clips = clips || clip;
            if (const GPointer<apt::Value> value = valueAt(geometry, drawn, choices, x, y))
            {
                return { row.Object, choices, click ? value : nullptr };
            }
            if (contains(geometry, drawn, MenuScript::clip(choices, "mLeftAnimation"), x, y, ChoiceMargin))
            {
                return { row.Object, nullptr, nullptr, click ? MenuInput::Left : MenuInput::None };
            }
            if (contains(geometry, drawn, MenuScript::clip(choices, "mRightAnimation"), x, y, ChoiceMargin))
            {
                return { row.Object, nullptr, nullptr, click ? MenuInput::Right : MenuInput::None };
            }
            if (contains(geometry, drawn, MenuScript::clip(choices, "mMovieClip"), x, y))
            {
                return { row.Object, nullptr, nullptr };
            }
            if (contains(geometry, drawn, clip, x, y))
            {
                return { row.Object, nullptr, nullptr, click && !choices ? MenuInput::Confirm : MenuInput::None };
            }
        }
        if (click && !buttons.nodes().empty())
        {
            const GPointer<apt::Value> focus = buttons.nodes().front().Object;
            // The mission map's points.
            const GPointer<apt::Value> map = MenuScript::member(MenuScript::root(), "MyMap");
            if (const GPointer<apt::Value> value = valueAt(geometry, drawn, map, x, y))
            {
                return { focus, map, value };
            }
            // A page without clips to point at takes a click anywhere.
            if (!clips)
            {
                return { focus, nullptr, nullptr, MenuInput::Confirm };
            }
        }
        return {};
    }

    MenuInput PointerNavigation::advance(const FocusGraph& buttons)
    {
        if (const FocusGraph::Node* row = buttons.find(m_Target.Button))
        {
            if (row->Step != MenuInput::None)
            {
                return row->Step;
            }
            if (m_Target.Value)
            {
                const FocusGraph values(MenuScript::member(m_Target.Choices, "mActive"), FocusGraph::Links::Values);
                if (const FocusGraph::Node* value = values.find(m_Target.Value); value && value->Step != MenuInput::None)
                {
                    return value->Step;
                }
            }
            return std::exchange(m_Target, {}).Action;
        }
        m_Target = {};
        return MenuInput::None;
    }

    void PointerNavigation::reset() noexcept
    {
        m_List = nullptr;
        m_Target = {};
    }

    MenuInput PointerNavigation::update(ClipGeometry& geometry, float x, float y, bool down, bool click, std::int32_t wheel, bool padActive)
    {
        const bool moved = x != m_PreviousX || y != m_PreviousY;
        m_PreviousX = x;
        m_PreviousY = y;
        if (padActive)
        {
            reset();
            return MenuInput::None;
        }
        if (!moved && !down && !m_Target.Button && wheel == 0)
        {
            return MenuInput::None;
        }
        const GPointer<apt::Value> list = MenuScript::menu();
        const GPointer<apt::Value> focus = MenuScript::member(list, "mFocusButton");
        if (!focus)
        {
            reset();
            return MenuInput::None;
        }
        if (m_List != list)
        {
            m_Target = {};
        }
        m_List = list;
        if (moved || down || m_Target.Button)
        {
            const FocusGraph buttons(focus, FocusGraph::Links::Buttons);
            if (moved || click)
            {
                const Target target = hit(geometry, m_DrawnOffset, buttons, x, y, click);
                if (click || target.Button != m_Target.Button)
                {
                    m_Target = target;
                }
            }
            if (const MenuInput command = advance(buttons); command != MenuInput::None)
            {
                return command;
            }
            if (down)
            {
                if (const MenuInput command = drag(geometry, m_DrawnOffset, buttons.nodes().front().Object, x, y); command != MenuInput::None)
                {
                    return command;
                }
            }
        }
        if (wheel != 0)
        {
            return wheel > 0 ? MenuInput::Up : MenuInput::Down;
        }
        return MenuInput::None;
    }
}
