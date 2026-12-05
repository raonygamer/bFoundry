#include <blackout/ui/options/ControlSetup.hpp>

#include <blackout/i18n/Captions.hpp>
#include <blackout/ui/MenuScript.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>
#include <blackout/ui/options/OptionLayout.hpp>

#include <blackout/Logger.hpp>

#include <algorithm>

namespace blackout::ui::options
{
    namespace
    {
        // The page's own rows, in Main.TextAnim: the last, which the runtime's follow, and
        // the first two, a row's pitch apart.
        constexpr std::string_view Anchor = "ManuallyConfigure_Text";
        constexpr std::string_view SourceClip = "_level4.Main.TextAnim.ManuallyConfigure_Text";
        constexpr std::string_view FirstRow = "ToggleCrouch_Text";
        constexpr std::string_view SecondRow = "InvertLook_Text";
        // Above the movie's own clips.
        constexpr std::int32_t FirstDepth = 256;
        // Bounds the walk to the last stock button.
        constexpr std::size_t MostSteps = 4;
        constexpr std::array<std::string_view, 8> Names = { "BO_Setup0", "BO_Setup1", "BO_Setup2", "BO_Setup3", "BO_Setup4", "BO_Setup5", "BO_Setup6", "BO_Setup7" };
    }

    std::string_view ControlSetup::buttonName(std::size_t index) noexcept
    {
        return index < Names.size() ? Names[index] : std::string_view();
    }

    bool ControlSetup::bind(MenuScript& script, TextBindings& texts, OptionPage& page, GPointer<apt::CIH> holder)
    {
        const GPointer<apt::Value> holderValue = holder.as<apt::Value>();
        m_Anchor = MenuScript::clip(holderValue, Anchor);
        const GPointer<apt::CIH> first = MenuScript::clip(holderValue, FirstRow);
        const GPointer<apt::CIH> second = MenuScript::clip(holderValue, SecondRow);
        if (!m_Anchor || !first || !second || page.Rows.empty() || page.Rows.size() > Names.size())
        {
            return false;
        }
        m_Pitch = second->Matrix.Y - first->Matrix.Y;
        // The stock button that highlights the anchor, from the focus down.
        GPointer<apt::Value> last = MenuScript::focus();
        for (std::size_t step = 0; step < MostSteps && last && MenuScript::clip(last, "movieClip") != m_Anchor; ++step)
        {
            last = MenuScript::member(last, "buttonDown");
        }
        if (!last || MenuScript::clip(last, "movieClip") != m_Anchor || m_Pitch <= 0.f)
        {
            return false;
        }
        const GPointer<apt::Value> top = MenuScript::member(last, "buttonDown");
        if (!top)
        {
            return false;
        }
        m_Rows.clear();
        for (std::size_t index = 0; index < page.Rows.size(); ++index)
        {
            Row row;
            row.Clip = script.copyClip(holder, SourceClip, Names[index], FirstDepth + static_cast<std::int32_t>(index));
            row.Caption = row.Clip ? texts.bind(script.script(), row.Clip, "", std::string("$") + std::string(Names[index])) : TextBindings::Binding{};
            if (!row.Caption)
            {
                return false;
            }
            m_Rows.push_back(row);
        }
        // The copies' frame actions, before they are made buttons.
        script.runActions();
        const GPointer<apt::Value> root = MenuScript::root().as<apt::Value>();
        for (std::size_t index = 0; index < m_Rows.size(); ++index)
        {
            const GPointer<apt::Value> button = m_Rows[index].Clip.as<apt::Value>();
            if (!script.makeButton(m_Rows[index].Clip, last) || !script.script().setMember(button, "actionSelectPage", OptionLayout::Title.Page) || !script.script().setMember(root, Names[index], button))
            {
                return false;
            }
        }
        for (const Row& row : m_Rows)
        {
            script.link(last, row.Clip.as<apt::Value>());
            last = row.Clip.as<apt::Value>();
        }
        script.link(last, top);
        m_Holder = holder;
        return true;
    }

    std::optional<std::size_t> ControlSetup::update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, fixes::layout::MenuInput input)
    {
        const GPointer<apt::CIH> main = MenuScript::clip(MenuScript::root().as<apt::Value>(), "Main");
        const GPointer<apt::CIH> holder = MenuScript::clip(main.as<apt::Value>(), "TextAnim");
        if (!holder)
        {
            return std::nullopt;
        }
        // Each time the page loads, its clips are new.
        if (holder != m_Holder || m_Rows.empty() || MenuScript::clip(holder.as<apt::Value>(), Names[0]) != m_Rows.front().Clip)
        {
            m_Holder = nullptr;
            if (!bind(script, texts, page, holder))
            {
                Logger::warn("the runtime's rows cannot be added to {}", Page);
                m_Rows.clear();
                return std::nullopt;
            }
        }
        const GPointer<apt::Value> focus = MenuScript::focus();
        std::optional<std::size_t> pressed;
        for (std::size_t index = 0; index < m_Rows.size(); ++index)
        {
            Row& row = m_Rows[index];
            row.Clip->Matrix.X = m_Anchor->Matrix.X;
            row.Clip->Matrix.Y = m_Anchor->Matrix.Y + static_cast<float>(index + 1) * m_Pitch;
            row.Clip->CXForm = m_Anchor->CXForm;
            TextBindings::write(row.Caption, captions.render(page.Rows[index].label(), true));
            if (input == fixes::layout::MenuInput::Confirm && focus == row.Clip.as<apt::Value>())
            {
                pressed = index;
            }
        }
        return pressed;
    }
}
