#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <string_view>

namespace foundry::ui::menus
{
    // The game's memory card message, in place of its page: the game's message and its
    // options, one to three (FE_MemcardOptionCount), going round, the focus on the one it
    // asks for (FE_MemcardOptionSelected); Confirm gives the game the one chosen
    // (MemcardSelectOption). Which prompts show is the game's (FE_MemcardPrompt); Back
    // does nothing. See docs/native-menus.md.
    class FOUNDRY_API MemcardMessageScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "MemcardMessage";

        explicit MemcardMessageScene(PageScripts& scripts);

    protected:
        void prepare() override;
    };
}
