#include <blackout/ui/options/OptionList.hpp>

#include <blackout/i18n/Captions.hpp>
#include <blackout/ui/MenuScript.hpp>
#include <blackout/ui/animation/SelectorLayout.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>

#include <blackout/Logger.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <numeric>

namespace blackout::ui::options
{
    namespace
    {
        using fixes::layout::MenuInput;

        // The depths the rows' clips are duplicated at: above the movie's own.
        constexpr std::int32_t FirstDepth = 256;
        // Where a row's value ends, short of the row's right edge.
        constexpr float ValueMargin = 10.f;
        constexpr float Tolerance = .001f;
        // The share of its colour a row that cannot change now is shown at.
        constexpr float Greyed = .45f;
        // Bounds the walk around the ring of buttons.
        constexpr std::size_t MostButtons = 64;

        // The button in the ring from start that highlights label, or null.
        GPointer<apt::Value> buttonFor(GPointer<apt::Value> start, GPointer<apt::CIH> label)
        {
            GPointer<apt::Value> button = start;
            for (std::size_t count = 0; button && count < MostButtons; ++count)
            {
                if (MenuScript::clip(button, "movieClip") == label)
                {
                    return button;
                }
                button = MenuScript::member(button, "buttonDown");
                if (button == start)
                {
                    break;
                }
            }
            return nullptr;
        }
    }

    void OptionList::reset(std::size_t focus) noexcept
    {
        m_Restore = focus;
        m_Focused = focus;
        m_Layout = nullptr;
        m_Holder = nullptr;
        m_Anchor = nullptr;
        m_Rows.clear();
        m_Stock = 0;
        m_Title = {};
        m_Offset = 0.f;
    }

    bool OptionList::addStock(GPointer<apt::CIH> holder, const OptionPage& page, float& next)
    {
        std::vector<std::size_t> indices;
        if (m_Layout->KeepsStock)
        {
            indices.resize(m_Layout->StockCount);
            std::iota(indices.begin(), indices.end(), std::size_t(0));
        }
        else if (page.StockFrom == m_Layout)
        {
            indices = page.StockRows;
        }
        const GPointer<apt::Value> start = m_Layout->FirstButton.empty() ? MenuScript::focus() : MenuScript::member(MenuScript::root(), m_Layout->FirstButton);
        for (const std::size_t index : indices)
        {
            if (index >= m_Layout->StockCount)
            {
                return false;
            }
            const auto& names = m_Layout->Stock[index];
            if (m_Rows.empty())
            {
                m_FirstStock = names[0];
            }
            Row& row = m_Rows.emplace_back();
            row.Name = MenuScript::clip(holder.as<apt::Value>(), names[0]);
            row.Button = row.Name ? buttonFor(start, row.Name) : nullptr;
            if (!row.Button)
            {
                return false;
            }
            float below = 0.f;
            for (const std::string_view name : names)
            {
                const GPointer<apt::CIH> part = name.empty() ? nullptr : MenuScript::clip(holder.as<apt::Value>(), name);
                if (!name.empty() && !part)
                {
                    return false;
                }
                if (part)
                {
                    row.Parts.push_back({ part, part->Matrix.Y - row.Name->Matrix.Y });
                    below = std::max(below, row.Parts.back().Offset);
                }
            }
            // Kept rows stay where they are; taken rows lead the page, a row's value below
            // its label taking lines of its own.
            row.Shown = m_Layout->KeepsStock;
            row.Y = m_Layout->KeepsStock ? row.Name->Matrix.Y - m_Base : next;
            next = row.Y + m_Pitch * (1.f + std::ceil(below / m_Pitch - Tolerance));
        }
        m_Stock = m_Rows.size();
        if (m_Layout->KeepsStock)
        {
            // The page's rows follow at the pitch between the last two, scrolled within the
            // stock rows' span.
            if (m_Stock < 2)
            {
                return false;
            }
            if (m_Layout->Pitch <= 0.f)
            {
                m_Pitch = m_Rows[m_Stock - 1].Y - m_Rows[m_Stock - 2].Y;
            }
            m_Window = m_Rows.back().Y - m_Rows.front().Y;
            next = m_Rows.back().Y + m_Pitch;
        }
        return m_Pitch > 0.f;
    }

    bool OptionList::build(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, GPointer<apt::CIH> holder, std::string_view backPage)
    {
        const GPointer<apt::CIH> root = MenuScript::root();
        const GPointer<apt::Value> menu = MenuScript::menu();
        m_Anchor = MenuScript::clip(holder.as<apt::Value>(), m_Layout->Anchor);
        if (!menu || !m_Anchor)
        {
            return false;
        }
        m_Rows.clear();
        m_Base = m_Anchor->Matrix.Y;
        m_Scale = m_Layout->Scale > 0.f ? m_Layout->Scale : m_Anchor->Matrix.A;
        m_Pitch = m_Layout->Pitch > 0.f ? m_Layout->Pitch : 1.f;
        float next = 0.f;
        if (!addStock(holder, page, next))
        {
            return false;
        }
        const GPointer<apt::Value> first = m_Layout->FirstButton.empty() ? (m_Stock != 0 ? m_Rows.front().Button : nullptr) : MenuScript::member(root, m_Layout->FirstButton);
        const GPointer<apt::Value> select = MenuScript::member(first, "Select");
        // The page that keeps its rows has its own presses, as Blackout Legacy left them.
        if (!first || (!select && !m_Layout->KeepsStock) || m_Scale <= 0.f || (page.Rows.empty() && m_Stock == 0))
        {
            return false;
        }
        if (!m_Layout->KeepsStock)
        {
            std::size_t visible = m_Layout->VisibleRows;
            if (!m_Layout->Legend.empty())
            {
                // As many as fit between the first row and the prompts.
                const GPointer<apt::CIH> legend = MenuScript::clip(MenuScript::clip(root.as<apt::Value>(), "Main").as<apt::Value>(), m_Layout->Legend);
                if (!legend)
                {
                    return false;
                }
                const float room = legend->Matrix.Y - holder->Matrix.Y - m_Base;
                visible = room >= m_Pitch ? static_cast<std::size_t>(room / m_Pitch) : 1;
            }
            m_Window = static_cast<float>(std::max<std::size_t>(visible, 1) - 1) * m_Pitch;
        }
        for (std::size_t index = 0; index < page.Rows.size(); ++index)
        {
            Row& row = m_Rows.emplace_back();
            const auto depth = FirstDepth + 2 * static_cast<std::int32_t>(index);
            row.Name = script.copyClip(holder, m_Layout->SourceClip, std::format("BO_Row{}", index), depth);
            row.Value = script.copyClip(holder, m_Layout->SourceClip, std::format("BO_Value{}", index), depth + 1);
            if (!row.Name || !row.Value)
            {
                return false;
            }
            row.Button = row.Name.as<apt::Value>();
            row.Y = next + m_Pitch * static_cast<float>(index);
            row.Label = texts.bind(script.script(), row.Name, "", std::format("$BO_UI_ROW_{}", index));
            row.Setting = texts.bind(script.script(), row.Value, "", std::format("$BO_UI_VALUE_{}", index));
            if (!row.Label || !row.Setting)
            {
                return false;
            }
        }
        // The copies' frame actions, before they are made buttons.
        script.runActions();
        for (std::size_t index = m_Stock; index < m_Rows.size(); ++index)
        {
            const Row& row = m_Rows[index];
            if (const GPointer<apt::CIH> label = row.Name->firstChild())
            {
                label->Matrix.A = label->Matrix.D = 1.f;
            }
            // A row's own press is the runtime's: the movie's Select does nothing of its own.
            if (!script.makeButton(row.Name, first) || (select && !script.script().setMember(row.Button, "actionSelectFunction", select)))
            {
                return false;
            }
        }
        for (std::size_t index = 0; index < m_Rows.size(); ++index)
        {
            script.link(m_Rows[index == 0 ? m_Rows.size() - 1 : index - 1].Button, m_Rows[index].Button);
        }
        m_Title = m_Layout->TitleField.empty() ? TextBindings::Binding{} : texts.bind(script.script(), holder, m_Layout->TitleField, "$BO_UI_TITLE");
        TextBindings::write(m_Title, captions.render(page.Title, true));
        // Back goes to the game page asked for.
        if (!script.script().clearMember(menu, "mfuncFunctionBack") || !script.script().setMember(menu, "mstrPageBack", backPage))
        {
            return false;
        }
        if (m_Layout->HiddenDepth != 0)
        {
            if (const GPointer<apt::CIH> clip = holder->childAtDepth(m_Layout->HiddenDepth))
            {
                clip->setVisible(false);
            }
        }
        // Taken rows show again as they are placed.
        for (std::size_t index = 0; index < m_Layout->StockCount && !m_Layout->KeepsStock; ++index)
        {
            for (const std::string_view name : m_Layout->Stock[index])
            {
                if (const GPointer<apt::CIH> clip = name.empty() ? nullptr : MenuScript::clip(holder.as<apt::Value>(), name))
                {
                    clip->setVisible(false);
                }
            }
        }
        m_Holder = holder;
        const std::size_t focus = std::min(m_Restore, m_Rows.size() - 1);
        m_Offset = 0.f;
        m_Offset = offsetFor(focus);
        m_Focused = focus;
        place();
        script.setFocus(m_Rows[focus].Button);
        return true;
    }

    bool OptionList::built(const OptionLayout& layout, GPointer<apt::CIH> holder) const
    {
        // Each time the page loads, its clips are new.
        const GPointer<apt::CIH> firstRow = m_Rows.size() > m_Stock ? m_Rows[m_Stock].Name : nullptr;
        return m_Layout == &layout && holder && holder == m_Holder && !m_Rows.empty() && (!firstRow || MenuScript::clip(holder.as<apt::Value>(), "BO_Row0") == firstRow) &&
               (m_Stock == 0 || MenuScript::clip(holder.as<apt::Value>(), m_FirstStock) == m_Rows.front().Name);
    }

    std::vector<bjit::Address> OptionList::values() const
    {
        std::vector<bjit::Address> clips;
        for (const Row& row : m_Rows)
        {
            if (row.Value)
            {
                clips.push_back(row.Value.address());
            }
            // A stock row's clips after its label show its value.
            for (std::size_t part = 1; part < row.Parts.size(); ++part)
            {
                clips.push_back(row.Parts[part].Clip.address());
            }
        }
        return clips;
    }

    void OptionList::follow()
    {
        if (!m_Layout)
        {
            return;
        }
        const GPointer<apt::CIH> root = MenuScript::root();
        const GPointer<apt::CIH> main = root ? MenuScript::clip(root.as<apt::Value>(), "Main") : nullptr;
        const GPointer<apt::CIH> holder = !main || m_Layout->Holder.empty() ? main : MenuScript::clip(main.as<apt::Value>(), m_Layout->Holder);
        if (built(*m_Layout, holder) && MenuScript::clip(holder.as<apt::Value>(), m_Layout->Anchor) == m_Anchor)
        {
            place();
        }
    }

    float OptionList::offsetFor(std::size_t index) const noexcept
    {
        const float y = m_Rows[index].Y;
        return std::clamp(m_Offset, std::max(0.f, y - m_Window), y);
    }

    void OptionList::place()
    {
        // Where the stock row's text field sits in its clip, which the copies' start at.
        const GPointer<apt::CIH> anchorField = m_Anchor->firstChild();
        const float origin = anchorField ? anchorField->Matrix.X : 0.f;
        // The draws between frames show the rows as their drawn place is in the window.
        m_Viewport.bind(m_Anchor->Parent);
        const animation::ClipViewport::Range window = { m_Base, m_Base + m_Window };
        for (Row& row : m_Rows)
        {
            const float below = row.Y - m_Offset;
            const float y = m_Base + below;
            const bool shown = below >= -Tolerance && below <= m_Window + Tolerance;
            if (!row.Parts.empty())
            {
                for (const Part& part : row.Parts)
                {
                    part.Clip->Matrix.Y = y + part.Offset;
                    m_Viewport.place(part.Clip, { window.First + part.Offset, window.Last + part.Offset });
                    if (!shown || !row.Shown)
                    {
                        part.Clip->setVisible(shown);
                    }
                }
                row.Shown = shown;
                continue;
            }
            for (const GPointer<apt::CIH> clip : { row.Name, row.Value })
            {
                clip->Matrix.A = clip->Matrix.D = m_Scale;
                const float contentX = clip == row.Value ? row.Columns.valueX() : 0.f;
                clip->Matrix.X = m_Anchor->Matrix.X + contentX;
                clip->Matrix.Y = y;
                m_Viewport.place(clip, window, contentX);
                clip->CXForm = m_Anchor->CXForm;
                if (!row.Available)
                {
                    clip->CXForm.Words[0] = std::bit_cast<std::uint32_t>(Greyed * std::bit_cast<float>(clip->CXForm.Words[0]));
                }
                clip->setVisible(shown);
            }
            const GPointer<apt::CIH> label = row.Name->firstChild();
            const GPointer<apt::CIH> value = row.Value->firstChild();
            if (label && value)
            {
                // Its scale is the highlight's, which enlarges it as the row takes the focus.
                label->Matrix.X = origin + row.Columns.labelX() / m_Scale;
                value->Matrix = label->Matrix;
                value->Matrix.X = origin;
                value->CXForm = label->CXForm;
            }
        }
    }

    OptionList::Result OptionList::update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, const OptionLayout& layout, const animation::SelectorLayout& selector, std::string_view backPage, MenuInput input)
    {
        Result result;
        const GPointer<apt::CIH> main = MenuScript::clip(MenuScript::root().as<apt::Value>(), "Main");
        const GPointer<apt::CIH> holder = layout.Holder.empty() ? main : MenuScript::clip(main.as<apt::Value>(), layout.Holder);
        if (!holder)
        {
            result.Shown = false;
            return result;
        }
        if (!built(layout, holder))
        {
            m_Layout = &layout;
            m_Stock = 0;
            if (!build(script, texts, captions, page, holder, backPage))
            {
                Logger::warn("ui: options page {} not shown over {}", page.Title, layout.Page);
                reset();
                result.Shown = false;
                return result;
            }
        }
        // As the language shown changes.
        TextBindings::write(m_Title, captions.render(page.Title, true));
        const GPointer<apt::Value> focus = MenuScript::focus();
        const GPointer<const Font> font = GameFonts::menu();
        // The values end at the selector's right tick, which the layout moves out with the
        // selector on a wide display.
        const float edge = main ? selector.rightEdge(main->child("ButtonSelector")) : 0.f;
        const float room = (edge > 0.f ? edge : layout.RightEdge) - ValueMargin;
        std::size_t focused = m_Rows.size();
        for (std::size_t index = 0; index < m_Rows.size(); ++index)
        {
            Row& row = m_Rows[index];
            const bool hasFocus = focus == row.Button;
            if (hasFocus)
            {
                focused = index;
            }
            if (index < m_Stock)
            {
                continue;
            }
            // The texts are drawn at the label's scale too, which the highlight enlarges.
            const GPointer<apt::CIH> label = row.Name->firstChild();
            const float highlight = label && label->Matrix.A > 0.f ? label->Matrix.A : 1.f;
            const OptionRow& option = page.Rows[index - m_Stock];
            row.Available = option.available();
            row.Columns.draw(font, row.Label, row.Setting, captions.render(option.label(), true), captions.render(option.value(), true), m_Scale * highlight, room, hasFocus);
        }
        if (focused < m_Rows.size())
        {
            m_Focused = focused;
            // A stock row's presses are the game's.
            const bool own = focused >= m_Stock;
            if (own && page.Command && page.Command(focused - m_Stock, input))
            {
                result.Taken = true;
                input = MenuInput::None;
            }
            m_Offset = offsetFor(focused);
            if (own)
            {
                result.Details = page.Rows[focused - m_Stock].details();
            }
            const bool pressed = input == MenuInput::Left || input == MenuInput::Right || input == MenuInput::Confirm;
            if (own && pressed && !m_Rows[focused].Available)
            {
                result.Taken = true;
                input = MenuInput::None;
            }
            bool changed = false;
            switch (input)
            {
            case MenuInput::Up:
            case MenuInput::Down: {
                // Where the next row will show, for the movie's selector to move to it.
                const std::size_t next = (focused + (input == MenuInput::Up ? m_Rows.size() - 1 : 1)) % m_Rows.size();
                m_Rows[next].Name->Matrix.Y = m_Base + m_Rows[next].Y - offsetFor(next);
                break;
            }
            case MenuInput::Left:
            case MenuInput::Right:
                if (own)
                {
                    changed = page.Rows[focused - m_Stock].step(input == MenuInput::Left ? -1 : 1);
                }
                break;
            case MenuInput::Confirm:
                if (!own)
                {
                    break;
                }
                if (OptionPage* const linked = page.Rows[focused - m_Stock].linked())
                {
                    if (linked->Rows.empty())
                    {
                        script.playError();
                        result.Taken = true;
                        break;
                    }
                    // The movie's press loads the game page the linked page shows over.
                    const OptionLayout& over = m_Layout->Links ? *m_Layout->Links : *m_Layout;
                    if (script.script().setMember(m_Rows[focused].Button, "actionSelectPage", over.Page) && script.script().clearMember(m_Rows[focused].Button, "actionSelectFunction"))
                    {
                        result.Opened = linked;
                    }
                    break;
                }
                changed = page.Rows[focused - m_Stock].press();
                break;
            default:
                break;
            }
            if (changed)
            {
                script.playChange();
            }
        }
        place();
        return result;
    }
}
