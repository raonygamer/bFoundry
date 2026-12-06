#include <foundry/ui/menus/ObjectivesScene.hpp>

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
        constexpr std::string_view MovieName = "pausemenuobjectives";
        constexpr std::string_view HintNative = "ChangeObjectiveHint";
        constexpr std::string_view Difficulty = "FEDiffMode";
        // The difficulties whose objectives apply: on the first, all but the secondary; on
        // the second, all; on the others, none.
        constexpr std::int32_t MostApply = 1;
        constexpr std::int32_t AllApply = 2;

        // The objectives by their hints' numbers, from 1: their buttons, and their ratings
        // where they have them.
        struct Objective
        {
            std::string_view Button;
            std::string_view Rating;
        };

        constexpr std::array<Objective, 5> Objectives = { {
            { "Main.SecondaryObjective", "Main.SecondaryRating" },
            { "Main.BlackMailObjective", "Main.BlackMailRating" },
            { "Main.IntelObjective", "Main.IntelRating" },
            { "Main.ReconObjective", "Main.ReconRating" },
            { "Main.ArmamentObjective", "Main.ArmamentRating" },
        } };
        constexpr std::size_t Secondary = 0;
        // The focus starts on the blackmail objective.
        constexpr std::size_t FirstFocus = 1;
        constexpr std::array<std::string_view, 2> HiddenTicks = { "Main.Recon.Tick", "Main.Armament.Tick" };
    }

    ObjectivesScene::ObjectivesScene(PageScripts& scripts) :
        MenuScene(scripts, std::string(MovieName))
    {
    }

    void ObjectivesScene::prepare()
    {
        for (const std::string_view tick : HiddenTicks)
        {
            clip().setVisible(tick, false);
        }
        std::array<Button*, Objectives.size()> ring{};
        for (std::size_t index = 0; index < Objectives.size(); ++index)
        {
            Button& button = addButton(std::string(Objectives[index].Button));
            button.HighlightNative = std::string(HintNative);
            button.HighlightValue = std::to_string(index + 1);
            ring[index] = &button;
        }
        for (std::size_t index = 0; index < ring.size(); ++index)
        {
            ring[index]->Down = ring[(index + 1) % ring.size()];
            ring[index]->Up = ring[(index + ring.size() - 1) % ring.size()];
        }
        setFocus(*ring[FirstFocus]);
        setPageBack("PauseMenu");
        scripts().call("SetCurrentObjectives");
        // Complete where the objective applies, Not Applicable where not, as SetMostVisible
        // and SetDestructVisible show them.
        const std::optional<PageScripts::Value> difficulty = scripts().variable(Difficulty);
        const auto* const mode = difficulty ? std::get_if<std::int32_t>(&*difficulty) : nullptr;
        const bool most = mode && (*mode == MostApply || *mode == AllApply);
        const bool secondary = mode && *mode == AllApply;
        for (std::size_t index = 0; index < Objectives.size(); ++index)
        {
            const bool applies = index == Secondary ? secondary : most;
            for (const std::string_view clip : { Objectives[index].Button, Objectives[index].Rating })
            {
                const std::string path(clip);
                this->clip().setVisible(path + ".Complete", applies);
                this->clip().setVisible(path + ".NotApplicable", !applies);
                this->clip().setVisible(path + ".Incomplete", false);
            }
        }
    }
}
