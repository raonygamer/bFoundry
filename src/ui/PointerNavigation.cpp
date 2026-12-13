#include <foundry/ui/PointerNavigation.hpp>

#include <foundry/ui/ClipGeometry.hpp>
#include <foundry/ui/MenuScript.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui
{
    /// Presses accepted by the front end.
    using black::MenuInput;

    namespace
    {
        /// Extra stage units around a value or arrow for hit testing.
        constexpr float ChoiceMargin = 6.f;

        /// Tests a clip's visible stage bounds at its drawn position.
        ///
        /// @param geometry Measures visible clips on the stage.
        /// @param drawn Optional correction from clip placement to drawn position.
        /// @param clip Candidate under the pointer.
        /// @param x Horizontal pointer position on the stage.
        /// @param y Vertical pointer position on the stage.
        /// @param pad Extra margin around the hit area in stage units.
        /// @param across Optional output for horizontal fraction from the unpadded left edge when bounds exist.
        /// @return True for a hit including the padded edges, false for missing or hidden clips.
        bool Contains(ClipGeometry& geometry, const PointerNavigation::DrawnOffset& drawn, GPointer<apt::CIH> clip, float x, float y, float pad = 0.f, float* across = nullptr)
        {
            std::optional<apt::Bounds> box = clip ? geometry.StageBounds(clip) : std::nullopt;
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

        /// Searches the values linked from mActive in focus order.
        ///
        /// @param geometry Measures visible clips on the stage.
        /// @param drawn Optional correction from clip placement to drawn position.
        /// @param choices Row's value list or the mission map.
        /// @param x Horizontal pointer position on the stage.
        /// @param y Vertical pointer position on the stage.
        /// @return First value whose movieClip is under the pointer, or null.
        GPointer<apt::Value> ValueAt(ClipGeometry& geometry, const PointerNavigation::DrawnOffset& drawn, GPointer<apt::Value> choices, float x, float y)
        {
            const FocusGraph graph(MenuScript::Member(choices, "mActive"), FocusGraph::Links::Values);
            for (const FocusGraph::Node& node : graph.GetNodes())
            {
                if (Contains(geometry, drawn, MenuScript::Clip(node.Object, "movieClip"), x, y, ChoiceMargin))
                {
                    return node.Object;
                }
            }
            return nullptr;
        }

        /// Converts a held pointer into one step along the focused slider.
        ///
        /// @note BLACK's mChoiceList stores mValue on a 0 to 100 scale with increments of mChange.
        /// @param geometry Measures visible clips on the stage.
        /// @param drawn Optional correction from clip placement to drawn position.
        /// @param row Focused button that may hold a slider.
        /// @param x Horizontal pointer position on the stage.
        /// @param y Vertical pointer position on the stage.
        /// @return Left or Right beyond half a step, otherwise None, including a miss or a missing or invalid
        ///         slider.
        MenuInput Drag(ClipGeometry& geometry, const PointerNavigation::DrawnOffset& drawn, GPointer<apt::Value> row, float x, float y)
        {
            const GPointer<apt::Value> slider = MenuScript::Member(row, "mChoiceList");
            const GPointer<apt::Value> value = MenuScript::Member(slider, "mValue");
            const float step = static_cast<float>(apt::Number(MenuScript::Member(slider, "mChange")).value_or(0.));
            float across = 0.f;
            if (!value || !(step > 0.f) || !Contains(geometry, drawn, MenuScript::Clip(slider, "mMovieClip"), x, y, 0.f, &across))
            {
                return MenuInput::None;
            }
            const float offset = across * 100.f - static_cast<float>(apt::Number(value).value_or(0.));
            if (offset >= step * .5f)
            {
                return MenuInput::Right;
            }
            return offset <= -step * .5f ? MenuInput::Left : MenuInput::None;
        }
    }

    PointerNavigation::Target PointerNavigation::Hit(ClipGeometry& geometry, const PointerNavigation::DrawnOffset& drawn, const FocusGraph& buttons, float x, float y, bool click)
    {
        bool clips = false;
        for (const FocusGraph::Node& row : buttons.GetNodes())
        {
            const GPointer<apt::CIH> clip = MenuScript::Clip(row.Object, "movieClip");
            const GPointer<apt::Value> choices = MenuScript::Member(row.Object, "mChoiceList");
            clips = clips || clip;
            if (const GPointer<apt::Value> value = ValueAt(geometry, drawn, choices, x, y))
            {
                return { row.Object, choices, click ? value : nullptr };
            }
            if (Contains(geometry, drawn, MenuScript::Clip(choices, "mLeftAnimation"), x, y, ChoiceMargin))
            {
                return { row.Object, nullptr, nullptr, click ? MenuInput::Left : MenuInput::None };
            }
            if (Contains(geometry, drawn, MenuScript::Clip(choices, "mRightAnimation"), x, y, ChoiceMargin))
            {
                return { row.Object, nullptr, nullptr, click ? MenuInput::Right : MenuInput::None };
            }
            if (Contains(geometry, drawn, MenuScript::Clip(choices, "mMovieClip"), x, y))
            {
                return { row.Object, nullptr, nullptr };
            }
            if (Contains(geometry, drawn, clip, x, y))
            {
                return { row.Object, nullptr, nullptr, click && !choices ? MenuInput::Confirm : MenuInput::None };
            }
        }
        if (click && !buttons.GetNodes().empty())
        {
            const GPointer<apt::Value> focus = buttons.GetNodes().front().Object;
            // The mission map's points.
            const GPointer<apt::Value> map = MenuScript::Member(MenuScript::GetRoot(), "MyMap");
            if (const GPointer<apt::Value> value = ValueAt(geometry, drawn, map, x, y))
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

    MenuInput PointerNavigation::Advance(const FocusGraph& buttons)
    {
        if (const FocusGraph::Node* row = buttons.Find(target.Button))
        {
            if (row->Step != MenuInput::None)
            {
                return row->Step;
            }
            if (target.Value)
            {
                const FocusGraph values(MenuScript::Member(target.Choices, "mActive"), FocusGraph::Links::Values);
                if (const FocusGraph::Node* value = values.Find(target.Value); value && value->Step != MenuInput::None)
                {
                    return value->Step;
                }
            }
            return std::exchange(target, {}).Action;
        }
        target = {};
        return MenuInput::None;
    }

    void PointerNavigation::Reset() noexcept
    {
        list = nullptr;
        target = {};
    }

    MenuInput PointerNavigation::Update(ClipGeometry& geometry, float x, float y, bool down, bool click, std::int32_t wheel, bool padActive)
    {
        const bool moved = x != previousX || y != previousY;
        previousX = x;
        previousY = y;
        if (padActive)
        {
            Reset();
            return MenuInput::None;
        }
        if (!moved && !down && !target.Button && wheel == 0)
        {
            return MenuInput::None;
        }
        const GPointer<apt::Value> menu = MenuScript::GetMenu();
        const GPointer<apt::Value> focus = MenuScript::Member(menu, "mFocusButton");
        if (!focus)
        {
            Reset();
            return MenuInput::None;
        }
        if (list != menu)
        {
            target = {};
        }
        list = menu;
        if (moved || down || target.Button)
        {
            const FocusGraph buttons(focus, FocusGraph::Links::Buttons);
            if (moved || click)
            {
                const Target hitTarget = Hit(geometry, drawnOffset, buttons, x, y, click);
                if (click || hitTarget.Button != target.Button)
                {
                    target = hitTarget;
                }
            }
            if (const MenuInput command = Advance(buttons); command != MenuInput::None)
            {
                return command;
            }
            if (down)
            {
                if (const MenuInput command = Drag(geometry, drawnOffset, buttons.GetNodes().front().Object, x, y); command != MenuInput::None)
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
