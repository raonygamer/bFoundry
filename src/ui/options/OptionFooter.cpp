#include <blackout/ui/options/OptionFooter.hpp>

#include <blackout/i18n/Captions.hpp>
#include <blackout/ui/MenuScript.hpp>

#include <bit>
#include <cstddef>
#include <string_view>

namespace blackout::ui::options
{
    namespace
    {
        // The copies of the BACK prompt's text, above the movie's own clips.
        constexpr std::array<std::string_view, 2> Names = { "BO_Apply", "BO_Defaults" };
        constexpr std::array<std::string_view, 2> Variables = { "$BO_OPTION_APPLY", "$BO_OPTION_DEFAULTS" };
        constexpr std::int32_t FirstDepth = 310;
        constexpr std::string_view Source = "_level4.Main.BackPrompt.Text";
        // Right of BACK, and between the legend's rows, in the movie's units.
        constexpr float Indent = 110.f;
        constexpr float RowPitch = 28.f;
        // The colour a command that cannot run now is shown at.
        constexpr float Dimmed = .45f;
        constexpr std::string_view SettingsLabel = "blackout-interface/settings";
    }

    bool OptionFooter::bind(MenuScript& script, TextBindings& texts, GPointer<apt::CIH> legend, FooterControls& controls)
    {
        for (std::size_t index = 0; index < m_Items.size(); ++index)
        {
            Item& item = m_Items[index];
            if (item.Clip)
            {
                controls.hideGlyph(item.Clip);
            }
            item = {};
            item.Clip = MenuScript::clip(legend.as<apt::Value>(), Names[index]);
            if (!item.Clip)
            {
                item.Clip = script.copyClip(legend, Source, Names[index], FirstDepth + static_cast<std::int32_t>(index));
            }
            item.Field = item.Clip ? texts.bind(script.script(), item.Clip, "", Variables[index]) : TextBindings::Binding{};
            if (!item.Field)
            {
                return false;
            }
        }
        m_Legend = legend;
        return true;
    }

    OptionFooter::Outcome OptionFooter::update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, const OptionPage* details, FooterControls& controls)
    {
        const GPointer<apt::CIH> main = MenuScript::clip(MenuScript::root().as<apt::Value>(), "Main");
        const GPointer<apt::CIH> legend = MenuScript::clip(main.as<apt::Value>(), "BackPrompt");
        const GPointer<apt::CIH> anchor = legend ? MenuScript::clip(legend.as<apt::Value>(), "Text") : nullptr;
        if (!anchor)
        {
            return Outcome::None;
        }
        // Each time the page loads, its clips are new.
        if (legend != m_Legend || MenuScript::clip(legend.as<apt::Value>(), Names[0]) != m_Items[0].Clip)
        {
            m_Legend = nullptr;
            if (!bind(script, texts, legend, controls))
            {
                m_Items = {};
                return Outcome::None;
            }
        }
        Outcome outcome = Outcome::None;
        for (std::size_t index = 0; index < m_Items.size(); ++index)
        {
            const auto command = static_cast<OptionCommand>(index);
            const OptionAction& action = page.Actions[index];
            Item& item = m_Items[index];
            const bool offersDetails = details && command == OptionCommand::Apply;
            const bool offered = offersDetails || (!action.Label.empty() && action.Run);
            item.Clip->setVisible(offered);
            const bool held = controls.held(command);
            if (!offered)
            {
                controls.hideGlyph(item.Clip);
                item.Held = true;
                continue;
            }
            const bool enabled = offersDetails || !action.Enabled || action.Enabled();
            item.Clip->Matrix = anchor->Matrix;
            item.Clip->Matrix.X += Indent;
            item.Clip->Matrix.Y -= command == OptionCommand::Apply ? RowPitch : 0.f;
            item.Clip->CXForm.Words[0] = std::bit_cast<std::uint32_t>(enabled ? 1.f : Dimmed);
            TextBindings::write(item.Field, captions.render(offersDetails ? SettingsLabel : std::string_view(action.Label), true));
            controls.showGlyph(item.Clip, command);
            if (enabled && held && !item.Held)
            {
                if (offersDetails)
                {
                    outcome = Outcome::Details;
                }
                else if (action.Run())
                {
                    if (page.Closed)
                    {
                        page.Closed();
                    }
                    script.playChange();
                    outcome = Outcome::Ran;
                }
            }
            item.Held = held;
        }
        return outcome;
    }
}
