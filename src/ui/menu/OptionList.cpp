#include "OptionList.hpp"
#include "../animation/MenuAnimation.hpp"
#include "../animation/SelectorLayout.hpp"
#include "ProgressBars.hpp"
#include "SharedCategories.hpp"
#include <algorithm>
#include <blackout/FlashClip.hpp>
#include <blackout/MenuNavigation.hpp>
#include <cmath>
#include <cstdio>

namespace ui
{
    namespace
    {
        using ClipPointer = blackout::GPointer<Clip>;

        ClipPointer copy(const blackout::MenuScript& script, std::uint32_t holder, const char* name, int depth, const OptionLayout& layout)
        {
            auto clip = ClipPointer(script.member(holder, name));
            if (!clip)
            {
                char level[16];
                std::snprintf(level, sizeof(level), "%d", depth);
                clip = ClipPointer(script.duplicateClip(holder, layout.SourceClip, name, level));
            }
            if (!clip || !clip->Data || clip->Data.address() == blackout::movie::NoData)
                return {};
            clip->Data->Flags &= ~blackout::movie::PlayingFlag;
            clip->Transform.A = clip->Transform.D = layout.Scale;
            return clip;
        }
    }

    bool OptionList::build(const blackout::MenuScript& script, const blackout::OptionScreen& screen, std::uint32_t holder, std::uint32_t menu, const char* backPage, const blackout::RetailOptionRows* native)
    {
        auto first = script.member(script.Root, m_Layout->FirstButton);
        auto nothing = script.method(first, "Select");
        m_Anchor = ClipPointer(script.member(holder, m_Layout->Anchor));
        if (!first || !nothing || !m_Anchor)
            return false;
        m_Selector = ClipPointer(script.member(script.member(script.Root, "Main"), "ButtonSelector"));
        m_NativeCount = native ? native->Count : 0;
        m_Count = screen.Count + m_NativeCount;
        m_Rows.resize(m_Count);
        std::size_t line = 0;
        for (std::size_t i = 0; i < m_NativeCount; ++i)
        {
            const auto& spec = native->Rows[i];
            auto& row = m_Rows[i];
            row.Name = ClipPointer(script.member(holder, spec.Label));
            row.Button = m_Layout->buttonFor(script, spec.Button, row.Name.address());
            row.Value = ClipPointer(spec.Value ? script.member(holder, spec.Value) : 0);
            if (!row.Button || !row.Name || (spec.Value && !row.Value) || script.member(row.Button, "movieClip") != row.Name.address())
                return false;
            row.ValueOffset = row.Value ? row.Value->Transform.Y - row.Name->Transform.Y : 0.f;
            row.Line = line;
            line += 1 + std::size_t(std::ceil(std::max(0.f, row.ValueOffset) / m_Layout->Pitch));
        }
        for (std::size_t i = 0; i < screen.Count; ++i)
        {
            auto& row = m_Rows[m_NativeCount + i];
            row.Line = line++;
            char name[24], binding[32];
            std::snprintf(name, sizeof(name), "BO_Row%zu", i);
            row.Name = copy(script, holder, name, 256 + 2 * static_cast<int>(i), *m_Layout);
            std::snprintf(name, sizeof(name), "BO_Value%zu", i);
            row.Value = copy(script, holder, name, 257 + 2 * static_cast<int>(i), *m_Layout);
            row.Button = row.Name.address();
            if (!row.Name || !row.Value)
                return false;
            std::snprintf(binding, sizeof(binding), "$BO_UI_ROW_%zu", i);
            row.Label = script.bindText(row.Name.address(), nullptr, binding);
            std::snprintf(binding, sizeof(binding), "$BO_UI_VALUE_%zu", i);
            row.Setting = script.bindText(row.Value.address(), nullptr, binding);
            if (!row.Label || !row.Setting)
                return false;
        }
        script.runActions();
        for (std::size_t i = 0; i < m_Count; ++i)
        {
            const auto name = m_Rows[i].Button;
            if (i >= m_NativeCount && (!script.makeButton(name, first) || !script.setMember(name, "actionSelectFunction", nothing)))
                return false;
            if (i)
                script.link(m_Rows[i - 1].Button, name);
        }
        auto title = script.bindText(holder, "$FE_OPTIONS", "$BO_UI_TITLE");
        if (!title || !script.setMember(menu, "mfuncFunctionBack", 0) || !script.setString(menu, "mstrPageBack", backPage))
            return false;
        script.writeText(title, screen.Title, true);
        for (auto name : m_Layout->Stock)
            if (auto clip = name ? ClipPointer(script.member(holder, name)) : ClipPointer{})
                clip->Flags &= ~blackout::movie::ShownFlag;
        const auto focus = std::min(m_InitialFocus, m_Count - 1);
        script.link(m_Rows.back().Button, m_Rows.front().Button);
        m_Top = topFor(focus);
        place();
        script.setFocus(m_Rows[focus].Button);
        m_Holder = holder;
        return true;
    }

    bool OptionList::input(const blackout::MenuScript& script, const blackout::OptionScreen& screen, std::uint32_t menu, const blackout::OptionRowCommands* commands, const blackout::OptionLinks* links, std::size_t& selected)
    {
        if (!script.Input && !commands)
            return false;
        auto focus = script.member(menu, "mFocusButton");
        for (std::size_t i = 0; i < m_Count; ++i)
        {
            if (m_Rows[i].Button != focus)
                continue;
            if (commands && i >= m_NativeCount)
            {
                auto result = commands->poll(i - m_NativeCount, script.Input == blackout::menu::Back);
                if (result == blackout::RowCommandResult::Changed)
                    script.changeSound();
                if (result != blackout::RowCommandResult::Pass)
                    return true;
            }
            if (script.Input == blackout::menu::Up || script.Input == blackout::menu::Down)
            {
                MenuAnimation::invalidateLayout();
                const auto next = (i + (script.Input == blackout::menu::Up ? m_Count - 1 : 1)) % m_Count;
                m_Rows[next].Name->Transform.Y = m_Anchor->Transform.Y + m_Layout->Pitch * float(m_Rows[next].Line - topFor(next));
            }
            if (i < m_NativeCount)
                return false;
            const auto index = i - m_NativeCount;
            if (!m_Rows[i].Columns.enabled() && (script.Input == blackout::menu::Confirm || script.Input == blackout::menu::Left || script.Input == blackout::menu::Right))
                return true;
            using enum blackout::OptionAction;
            if (script.Input == blackout::menu::Confirm)
            {
                if (links && links->target(index))
                {
                    if (SharedCategories::empty(links->target(index)))
                    {
                        script.playErrorSound();
                        return true;
                    }
                    selected = index;
                }
                else if (screen.activate(index, Confirm) && SharedCategories::isAction(screen, index))
                    script.changeSound();
            }
            if (script.Input == blackout::menu::Left || script.Input == blackout::menu::Right)
                if (screen.activate(index, script.Input == blackout::menu::Left ? Previous : Next))
                    script.changeSound();
            break;
        }
        return false;
    }

    void OptionList::render(const blackout::MenuScript& script, const blackout::OptionScreen& screen, const blackout::MenuFont* metrics, const blackout::TextPresentation* captions, std::uint32_t focus, const blackout::OptionWidgets* widgets, const blackout::MenuGlyphs* glyphs)
    {
        const float edge = SelectorLayout::rightEdge(m_Selector);
        const float right = edge > 0.f ? edge : m_Layout->RightEdge;
        m_Room = right - 10.f;
        for (std::size_t i = 0; i < screen.Count; ++i)
        {
            auto& row = m_Rows[m_NativeCount + i];
            auto content = screen.row(i);
            row.Columns.setEnabled(SharedCategories::enabled(screen, i));
            row.Progress = SharedCategories::progress(screen, i);
            if (row.Progress >= 0.f)
                content.Value = "";
            const auto icon = widgets && glyphs ? widgets->icon(i) : nullptr;
            row.Columns.draw(script, metrics, m_Font, captions, row.Label, row.Setting, content.Label, content.Value, m_Layout->Scale, m_Room, icon != nullptr, focus == row.Button);
            if (icon)
                glyphs->place(script.CPU, row.Value.address(), icon);
        }
    }

    std::optional<std::size_t> OptionList::focused(const blackout::MenuScript& script) const
    {
        const auto focus = script.member(script.member(script.Root, "MyMenu"), "mFocusButton");
        for (std::size_t i = m_NativeCount; i < m_Rows.size(); ++i)
            if (m_Rows[i].Button == focus)
                return i - m_NativeCount;
        return std::nullopt;
    }

    std::size_t OptionList::topFor(std::size_t index) const
    {
        const auto start = m_Rows[index].Line;
        const auto end = index + 1 < m_Count ? m_Rows[index + 1].Line : start + 1;
        return std::clamp(m_Top, end > s_VisibleRows ? end - s_VisibleRows : 0, start);
    }

    void OptionList::place()
    {
        m_Window.bind(m_Anchor->Parent);
        const auto first = m_Anchor->Transform.Y;
        const auto last = first + (s_VisibleRows - 1) * m_Layout->Pitch;
        for (std::size_t i = 0; i < m_Count; ++i)
        {
            auto& row = m_Rows[i];
            if (i < m_NativeCount)
            {
                for (auto clip : { row.Name, row.Value })
                {
                    if (!clip)
                        continue;
                    const float offset = clip == row.Name ? 0.f : row.ValueOffset;
                    clip->Transform.Y = first + m_Layout->Pitch * (float(row.Line) - float(m_Top)) + offset;
                    showClip(clip, m_Window.place(clip, { first + offset, last + offset }));
                }
                continue;
            }
            for (auto clip : { row.Name, row.Value })
            {
                clip->Transform.A = clip->Transform.D = m_Layout->Scale;
                clip->Transform.X = m_Anchor->Transform.X + (clip == row.Value ? row.Columns.valueX() : 0.f);
                clip->Transform.Y = m_Anchor->Transform.Y + m_Layout->Pitch * (float(row.Line) - float(m_Top));
                showClip(clip, m_Window.place(clip, { first, last }, clip == row.Value ? row.Columns.valueX() : 0.f));
                row.Columns.copyColours(m_Anchor, clip);
            }
            auto firstChild = [](ClipPointer clip) -> ClipPointer
            {
                auto list = clip->Data->Children;
                return list && list->Head ? list->Head->Next : ClipPointer{};
            };
            auto from = firstChild(row.Name), to = firstChild(row.Value);
            if (from && to)
            {
                from->Transform.A = from->Transform.D = 1.f;
                const auto sourceField = firstChild(m_Anchor);
                const float origin = sourceField ? sourceField->Transform.X : 0.f;
                from->Transform.X = origin + row.Columns.labelX() / m_Layout->Scale;
                to->Transform = from->Transform;
                to->Transform.X = origin;
                std::copy_n(from->Colours, std::size(from->Colours), to->Colours);
            }
        }
    }

    bool OptionList::commit(const blackout::MenuFrame& frame)
    {
        if (!m_Count || !m_Holder || (m_Layout->Holder ? frame.member(frame.Main, m_Layout->Holder) : frame.Main) != m_Holder ||
            frame.member(m_Holder, "BO_Row0") != m_Rows[m_NativeCount].Name.address())
            return false;
        const auto focus = frame.member(frame.member(frame.Root, "MyMenu"), "mFocusButton");
        auto selected = std::ranges::find_if(m_Rows, [&](const Row& row)
        {
            return row.Button == focus;
        });
        if (selected != m_Rows.end())
            m_Top = topFor(selected - m_Rows.begin());
        place();
        placeBars();
        return true;
    }

    void OptionList::placeBars()
    {
        // a share of the row, ending where its value would
        constexpr float width = 120.f, height = 11.f, drop = -6.f;
        ProgressBars::clear();
        const auto sourceField = firstChild(m_Anchor);
        const float inset = sourceField ? sourceField->Transform.X * m_Layout->Scale : 0.f;
        for (std::size_t i = m_NativeCount; i < m_Count; ++i)
        {
            const auto& row = m_Rows[i];
            if (row.Progress < 0.f || row.Line < m_Top || row.Line >= m_Top + s_VisibleRows || !(row.Name->Flags & blackout::movie::ShownFlag))
                continue;
            ProgressBars::Bar bar{ m_Anchor->Transform.X + inset + m_Room - width, row.Name->Transform.Y + drop, width, height, row.Progress };
            for (auto node = m_Anchor->Parent; node; node = node->Parent)
            {
                const auto& transform = node->Transform;
                bar.Left = bar.Left * transform.A + transform.X;
                bar.Top = bar.Top * transform.D + transform.Y;
                bar.Width *= transform.A;
                bar.Height *= transform.D;
            }
            ProgressBars::add(bar);
        }
    }

    std::vector<std::uint32_t> OptionList::values() const
    {
        std::vector<std::uint32_t> result;
        for (const auto& row : m_Rows)
            if (row.Value)
                result.push_back(row.Value.address());
        return result;
    }

    bool OptionList::layout(const blackout::MenuFrame& frame, RowReveal& reveal)
    {
        if (!commit(frame))
            return false;
        if (!m_Layout->Holder)
            return true;
        std::array<ClipHandle, s_VisibleRows> rows;
        std::size_t count = 0;
        for (const auto& row : m_Rows)
            if (row.Line >= m_Top && row.Line < m_Top + s_VisibleRows)
                rows[count++] = row.Name;
        reveal.update(frame, ClipHandle(m_Holder), true, { rows.data(), count }, 9, 1.f, false, true);
        for (const auto& row : m_Rows)
            if (row.Value && row.Line >= m_Top && row.Line < m_Top + s_VisibleRows)
                showClip(row.Value, (row.Name->Flags & blackout::movie::ShownFlag) != 0);
        return true;
    }

    bool OptionList::draw(const blackout::MenuScript& script, const blackout::OptionScreen& screen, const OptionLayout& layout, const char* backPage, const blackout::RetailOptionRows* native, const blackout::MenuFont* metrics, const blackout::TextPresentation* captions, const blackout::OptionWidgets* widgets, const blackout::MenuGlyphs* glyphs, const blackout::OptionRowCommands* commands, const blackout::OptionLinks* links, std::size_t& selected)
    {
        m_Layout = &layout;
        auto main = script.member(script.Root, "Main");
        auto holder = layout.Holder ? script.member(main, layout.Holder) : main;
        auto menu = script.member(script.Root, "MyMenu");
        if (!holder || !menu || !screen.Count)
            return false;
        const bool built = holder == m_Holder && script.member(holder, "BO_Row0") == m_Rows[m_NativeCount].Name.address();
        if (!built)
        {
            if (!build(script, screen, holder, menu, backPage, native))
                return false;
            if (widgets)
                widgets->begin();
            m_Font = metrics ? metrics->current(script.CPU) : 0;
        }
        const bool consuming = built && widgets && widgets->poll();
        render(script, screen, metrics, captions, script.member(menu, "mFocusButton"), widgets, glyphs);
        placeBars();
        return consuming || (built && input(script, screen, menu, commands, links, selected));
    }
}
