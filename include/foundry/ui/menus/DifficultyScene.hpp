#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <string_view>

namespace foundry::ui::menus
{
    // The difficulty select, in place of its page: easy, normal, hard and black ops, each
    // past easy open once the player has reached it (FE_MissionDifficulty) and locked until
    // then, out of the focus's way; a tick on each the player has finished
    // (FE_MissionDone). The focus starts on the last difficulty chosen, or the hardest open
    // one; as it moves, the game describes the difficulty it is on (UpdateDificulty), and
    // Confirm chooses it (SelectedDifficulty). Back is the game's (DifficultyBack). See
    // docs/native-menus.md.
    class FOUNDRY_API DifficultyScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "Difficulty";

        explicit DifficultyScene(PageScripts& scripts);

    protected:
        void prepare() override;
    };
}
