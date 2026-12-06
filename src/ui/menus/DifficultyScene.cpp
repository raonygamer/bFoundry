#include <foundry/ui/menus/DifficultyScene.hpp>

#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>

#include <array>
#include <string>
#include <variant>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie.
        constexpr std::string_view MovieName = "difficulty";
        constexpr std::string_view DescribeNative = "UpdateDificulty";
        constexpr std::string_view ChooseNative = "SelectedDifficulty";
        constexpr std::string_view BackNative = "DifficultyBack";
        // How many difficulties are open, from 1, which ones are finished, a bit each from
        // easy's, and which was last chosen, from 0.
        constexpr std::string_view Reached = "FE_MissionDifficulty";
        constexpr std::string_view Finished = "FE_MissionDone";
        constexpr std::string_view Chosen = "FE_DifficultySelection";
        // A locked difficulty's tick box is drawn at half its alpha.
        constexpr float LockedBox = 0.5f;

        constexpr std::array<std::string_view, 4> Difficulties = { "easy", "normal", "hard", "black" };

        std::int32_t integer(const PageScripts& scripts, std::string_view name)
        {
            const std::optional<PageScripts::Value> value = scripts.variable(name);
            const auto* const number = value ? std::get_if<std::int32_t>(&*value) : nullptr;
            return number ? *number : 0;
        }
    }

    DifficultyScene::DifficultyScene(PageScripts& scripts) :
        MenuScene(scripts, std::string(MovieName))
    {
    }

    void DifficultyScene::prepare()
    {
        const std::int32_t reached = integer(scripts(), Reached);
        const std::int32_t finished = integer(scripts(), Finished);
        // Easy and the difficulties reached since, going round: each opened one goes
        // between the last and easy.
        std::array<Button*, Difficulties.size()> buttons{};
        for (std::size_t index = 0; index < Difficulties.size(); ++index)
        {
            const std::string name(Difficulties[index]);
            const std::string text = "Main.TextAnim." + name;
            const std::string tick = text + "Tick";
            Button& button = addButton(text);
            button.HighlightNative = std::string(DescribeNative);
            button.HighlightValue = std::to_string(index);
            button.SelectFunction = [this, index]
            {
                scripts().call(ChooseNative, { std::to_string(index) });
            };
            buttons[index] = &button;
            clip().setVisible(tick + ".Tick", (finished & (1 << index)) != 0);
            const bool open = index == 0 || reached > static_cast<std::int32_t>(index);
            clip().setVisible(text + ".Locked", !open);
            clip().setVisible(text + ".normal_text", open);
            if (!open)
            {
                clip().setAlpha(tick + ".box", LockedBox);
                continue;
            }
            if (index > 0)
            {
                Button& last = *buttons[index - 1];
                last.Down = &button;
                button.Up = &last;
                button.Down = buttons[0];
                buttons[0]->Up = &button;
            }
        }
        // SetDifficultyPoint: the last chosen, or the hardest open one.
        const std::int32_t point = std::min(integer(scripts(), Chosen), reached - 1);
        if (point >= 0 && point < static_cast<std::int32_t>(buttons.size()))
        {
            setFocus(*buttons[static_cast<std::size_t>(point)]);
        }
        setBackNative(std::string(BackNative));
    }
}
