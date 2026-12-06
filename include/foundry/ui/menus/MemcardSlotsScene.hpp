#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <string_view>

namespace foundry::ui::menus
{
    // The game's memory card slots, in place of their page: three, going round, the focus
    // on the one the game asks for (FE_MemcardOptionSelected); Confirm gives the game the
    // slot chosen, and Back the fourth answer, going back (MemcardSelectOption). See
    // docs/native-menus.md.
    class FOUNDRY_API MemcardSlotsScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "MemcardSlots";

        explicit MemcardSlotsScene(PageScripts& scripts);

    protected:
        void prepare() override;

    private:
        void answer(std::int32_t option);
    };
}
