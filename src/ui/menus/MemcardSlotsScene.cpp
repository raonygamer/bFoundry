#include <foundry/ui/menus/MemcardSlotsScene.hpp>

#include <foundry/ui/PageScripts.hpp>

#include <array>
#include <string>
#include <variant>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie.
        constexpr std::string_view MovieName = "memcardslots";
        constexpr std::string_view Selected = "FE_MemcardOptionSelected";
        constexpr std::string_view SelectNative = "MemcardSelectOption";
        // Back's answer, after the slots'.
        constexpr std::int32_t BackOption = 3;
        // The films behind the page, as it sets them.
        constexpr std::int32_t Film = 2;
        constexpr std::int32_t LoopFilm = 1;

        constexpr std::array<std::string_view, 3> Slots = { "Main.TextAnim.memcardslot1_text", "Main.TextAnim.memcardslot2_text", "Main.TextAnim.memcardslot3_text" };
    }

    MemcardSlotsScene::MemcardSlotsScene(PageScripts& scripts) :
        MenuScene(scripts, std::string(MovieName))
    {
    }

    void MemcardSlotsScene::prepare()
    {
        std::array<Button*, Slots.size()> buttons{};
        for (std::size_t index = 0; index < Slots.size(); ++index)
        {
            Button& button = addButton(std::string(Slots[index]));
            button.SelectFunction = [this, index]
            {
                answer(static_cast<std::int32_t>(index));
            };
            buttons[index] = &button;
        }
        for (std::size_t index = 0; index < buttons.size(); ++index)
        {
            buttons[index]->Down = buttons[(index + 1) % buttons.size()];
            buttons[index]->Up = buttons[(index + buttons.size() - 1) % buttons.size()];
        }
        const std::optional<PageScripts::Value> value = scripts().variable(Selected);
        const auto* const selected = value ? std::get_if<std::int32_t>(&*value) : nullptr;
        if (selected && *selected >= 0 && *selected < static_cast<std::int32_t>(buttons.size()))
        {
            setFocus(*buttons[static_cast<std::size_t>(*selected)]);
        }
        setBackFunction([this]
        {
            answer(BackOption);
        });
        scripts().setVariable("FECurrentFmv", Film);
        scripts().setVariable("FELoopFmv", LoopFilm);
    }

    void MemcardSlotsScene::answer(std::int32_t option)
    {
        scripts().setVariable(Selected, option);
        scripts().call(SelectNative);
    }
}
