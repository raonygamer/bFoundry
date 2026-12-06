#include <foundry/ui/menus/MemcardMessageScene.hpp>

#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <variant>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie.
        constexpr std::string_view MovieName = "memcardmessage";
        constexpr std::string_view Count = "FE_MemcardOptionCount";
        constexpr std::string_view Selected = "FE_MemcardOptionSelected";
        constexpr std::string_view PromptSet = "FE_MemcardPrompt";
        constexpr std::string_view SelectNative = "MemcardSelectOption";
        // The prompts' sets, one shown by FE_MemcardPrompt, from 1: select, confirm and
        // back; select and confirm; select and back; confirm and back; confirm. The sixth
        // has none, and is never shown.
        constexpr std::string_view PromptSets = "Main.ButtonIconTypes.Type";
        constexpr std::int32_t PromptSetCount = 6;
        // The films behind the page, as it sets them.
        constexpr std::int32_t Film = 2;
        constexpr std::int32_t LoopFilm = 1;

        constexpr std::array<std::string_view, 3> Options = { "Main.memcardoption1_text", "Main.memcardoption2_text", "Main.memcardoption3_text" };

        std::int32_t integer(const PageScripts& scripts, std::string_view name)
        {
            const std::optional<PageScripts::Value> value = scripts.variable(name);
            const auto* const number = value ? std::get_if<std::int32_t>(&*value) : nullptr;
            return number ? *number : 0;
        }
    }

    MemcardMessageScene::MemcardMessageScene(PageScripts& scripts) :
        MenuScene(scripts, std::string(MovieName))
    {
    }

    void MemcardMessageScene::prepare()
    {
        std::array<Button*, Options.size()> buttons{};
        for (std::size_t index = 0; index < Options.size(); ++index)
        {
            Button& button = addButton(std::string(Options[index]));
            button.SelectFunction = [this, index]
            {
                scripts().setVariable(Selected, static_cast<std::int32_t>(index));
                scripts().call(SelectNative);
            };
            buttons[index] = &button;
        }
        // InitMessageBoxCommon.
        const std::int32_t shown = integer(scripts(), PromptSet);
        for (std::int32_t set = 1; set <= PromptSetCount; ++set)
        {
            clip().setVisible(std::string(PromptSets) + std::to_string(set), set == shown);
        }
        // The options there are, going round.
        const auto count = static_cast<std::size_t>(std::clamp(integer(scripts(), Count), 0, static_cast<std::int32_t>(Options.size())));
        for (std::size_t index = 0; index < count; ++index)
        {
            buttons[index]->Down = buttons[(index + 1) % count];
            buttons[index]->Up = buttons[(index + count - 1) % count];
        }
        if (count < 2)
        {
            buttons[0]->Up = nullptr;
            buttons[0]->Down = nullptr;
        }
        // The one asked for, at most the last.
        std::int32_t selected = integer(scripts(), Selected);
        if (selected >= static_cast<std::int32_t>(count))
        {
            selected = static_cast<std::int32_t>(count) - 1;
            scripts().setVariable(Selected, selected);
        }
        if (selected >= 0 && selected < static_cast<std::int32_t>(buttons.size()))
        {
            setFocus(*buttons[static_cast<std::size_t>(selected)]);
        }
        scripts().setVariable("FECurrentFmv", Film);
        scripts().setVariable("FELoopFmv", LoopFilm);
    }
}
