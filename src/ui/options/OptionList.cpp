#include <blackout/ui/options/OptionList.hpp>

#include <blackout/i18n/Captions.hpp>
#include <blackout/ui/MenuScript.hpp>
#include <blackout/ui/animation/SelectorLayout.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>

#include <blackout/Logger.hpp>

#include <algorithm>
#include <format>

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
    }

    void OptionList::reset(std::size_t focus) noexcept
    {
        m_Restore = focus;
        m_Focused = focus;
        m_Layout = nullptr;
        m_Holder = nullptr;
        m_Anchor = nullptr;
        m_Rows.clear();
        m_Title = {};
        m_Top = 0;
    }

    bool OptionList::build(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, GPointer<apt::CIH> holder, std::string_view backPage)
    {
        const GPointer<apt::CIH> root = MenuScript::root();
        const GPointer<apt::Value> first = MenuScript::member(root, m_Layout->FirstButton);
        const GPointer<apt::Value> select = MenuScript::member(first, "Select");
        const GPointer<apt::Value> menu = MenuScript::menu();
        m_Anchor = MenuScript::clip(holder.as<apt::Value>(), m_Layout->Anchor);
        if (!first || !select || !menu || !m_Anchor || page.Rows.empty())
        {
            return false;
        }
        m_Scale = m_Layout->Scale > 0.f ? m_Layout->Scale : m_Anchor->Matrix.A;
        m_Visible = m_Layout->VisibleRows;
        if (!m_Layout->Legend.empty())
        {
            // As many as fit between the first row and the prompts.
            const GPointer<apt::CIH> legend = MenuScript::clip(MenuScript::clip(root.as<apt::Value>(), "Main").as<apt::Value>(), m_Layout->Legend);
            if (!legend || m_Scale <= 0.f)
            {
                return false;
            }
            const float room = legend->Matrix.Y - holder->Matrix.Y - m_Anchor->Matrix.Y;
            m_Visible = room >= m_Layout->Pitch ? static_cast<std::size_t>(room / m_Layout->Pitch) : 1;
        }
        m_Rows.clear();
        m_Rows.resize(page.Rows.size());
        for (std::size_t index = 0; index < m_Rows.size(); ++index)
        {
            Row& row = m_Rows[index];
            const auto depth = FirstDepth + 2 * static_cast<std::int32_t>(index);
            row.Name = script.copyClip(holder, m_Layout->SourceClip, std::format("BO_Row{}", index), depth);
            row.Value = script.copyClip(holder, m_Layout->SourceClip, std::format("BO_Value{}", index), depth + 1);
            if (!row.Name || !row.Value)
            {
                return false;
            }
            row.Label = texts.bind(script.script(), row.Name, "", std::format("$BO_UI_ROW_{}", index));
            row.Setting = texts.bind(script.script(), row.Value, "", std::format("$BO_UI_VALUE_{}", index));
            if (!row.Label || !row.Setting)
            {
                return false;
            }
        }
        // The copies' frame actions, before they are made buttons.
        script.runActions();
        for (const Row& row : m_Rows)
        {
            if (const GPointer<apt::CIH> label = row.Name->firstChild())
            {
                label->Matrix.A = label->Matrix.D = 1.f;
            }
        }
        for (std::size_t index = 0; index < m_Rows.size(); ++index)
        {
            const GPointer<apt::Value> button = m_Rows[index].Name.as<apt::Value>();
            // A row's own press is the runtime's: the movie's Select does nothing of its own.
            if (!script.makeButton(m_Rows[index].Name, first) || !script.script().setMember(button, "actionSelectFunction", select))
            {
                return false;
            }
            script.link(m_Rows[index == 0 ? m_Rows.size() - 1 : index - 1].Name.as<apt::Value>(), button);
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
        for (std::size_t index = 0; index < m_Layout->StockCount; ++index)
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
        m_Top = 0;
        m_Top = topFor(focus);
        m_Focused = focus;
        place();
        script.setFocus(m_Rows[focus].Name.as<apt::Value>());
        return true;
    }

    std::size_t OptionList::topFor(std::size_t index) const noexcept
    {
        return std::clamp(m_Top, index + 1 > m_Visible ? index + 1 - m_Visible : 0, index);
    }

    void OptionList::place()
    {
        const float first = m_Anchor->Matrix.Y;
        const float last = first + static_cast<float>(m_Visible - 1) * m_Layout->Pitch;
        // Where the stock row's text field sits in its clip, which the copies' start at.
        const GPointer<apt::CIH> anchorField = m_Anchor->firstChild();
        const float origin = anchorField ? anchorField->Matrix.X : 0.f;
        for (std::size_t index = 0; index < m_Rows.size(); ++index)
        {
            Row& row = m_Rows[index];
            const float y = first + m_Layout->Pitch * (static_cast<float>(index) - static_cast<float>(m_Top));
            const bool shown = y >= first - Tolerance && y <= last + Tolerance;
            for (const GPointer<apt::CIH> clip : { row.Name, row.Value })
            {
                clip->Matrix.A = clip->Matrix.D = m_Scale;
                clip->Matrix.X = m_Anchor->Matrix.X + (clip == row.Value ? row.Columns.valueX() : 0.f);
                clip->Matrix.Y = y;
                clip->CXForm = m_Anchor->CXForm;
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
        const bool built = m_Layout == &layout && holder == m_Holder && !m_Rows.empty() && MenuScript::clip(holder.as<apt::Value>(), "BO_Row0") == m_Rows.front().Name;
        if (!built)
        {
            m_Layout = &layout;
            if (!build(script, texts, captions, page, holder, backPage))
            {
                Logger::warn("the options page {} cannot be shown over {}", page.Title, layout.Page);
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
            const bool hasFocus = focus == row.Name.as<apt::Value>();
            if (hasFocus)
            {
                focused = index;
            }
            // The texts are drawn at the label's scale too, which the highlight enlarges.
            const GPointer<apt::CIH> label = row.Name->firstChild();
            const float highlight = label && label->Matrix.A > 0.f ? label->Matrix.A : 1.f;
            row.Columns.draw(font, row.Label, row.Setting, captions.render(page.Rows[index].label(), true), captions.render(page.Rows[index].value(), true), m_Scale * highlight, room, hasFocus);
        }
        if (focused < m_Rows.size())
        {
            m_Focused = focused;
            if (page.Command && page.Command(focused, input))
            {
                result.Taken = true;
                input = MenuInput::None;
            }
            m_Top = topFor(focused);
            OptionRow& option = page.Rows[focused];
            bool changed = false;
            switch (input)
            {
            case MenuInput::Up:
            case MenuInput::Down: {
                // Where the next row will show, for the movie's selector to move to it.
                const std::size_t next = (focused + (input == MenuInput::Up ? m_Rows.size() - 1 : 1)) % m_Rows.size();
                m_Rows[next].Name->Matrix.Y = m_Anchor->Matrix.Y + m_Layout->Pitch * (static_cast<float>(next) - static_cast<float>(topFor(next)));
                break;
            }
            case MenuInput::Left:
            case MenuInput::Right:
                changed = option.step(input == MenuInput::Left ? -1 : 1);
                break;
            case MenuInput::Confirm:
                if (OptionPage* const linked = option.linked())
                {
                    // The movie's press loads the game page the linked page shows over.
                    const GPointer<apt::Value> button = m_Rows[focused].Name.as<apt::Value>();
                    const OptionLayout& over = m_Layout->Links ? *m_Layout->Links : *m_Layout;
                    if (script.script().setMember(button, "actionSelectPage", over.Page) && script.script().clearMember(button, "actionSelectFunction"))
                    {
                        result.Opened = linked;
                    }
                    break;
                }
                changed = option.press();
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
