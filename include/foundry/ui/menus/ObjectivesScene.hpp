#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <string_view>

namespace foundry::ui::menus
{
    // The pause menu's OBJECTIVES STATUS, in place of its page: the mission's objectives,
    // secondary, blackmail, intel, recon and armament, going round, each showing its hint
    // as it takes the focus (ChangeObjectiveHint), under the target and the ratings the game
    // fills in (SetCurrentObjectives). Which objectives apply follows the difficulty
    // (FEDiffMode). Back returns to the pause menu. See docs/native-menus.md.
    class FOUNDRY_API ObjectivesScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "PauseMenuObjectives";

        explicit ObjectivesScene(PageScripts& scripts);

    protected:
        void prepare() override;
    };
}
