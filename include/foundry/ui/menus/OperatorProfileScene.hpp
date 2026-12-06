#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <string_view>

namespace foundry::ui::menus
{
    // The title menu's OPERATOR PROFILE, in place of its page: the player's name, rank and
    // totals, which the game fills in (SetupOperatorProfileStrings), over its one button;
    // Confirm and Back return to the title menu. See docs/native-menus.md.
    class FOUNDRY_API OperatorProfileScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "OperatorProfile";

        explicit OperatorProfileScene(PageScripts& scripts);

    protected:
        void prepare() override;
    };
}
