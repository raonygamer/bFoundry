#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <cstdint>
#include <string_view>

namespace foundry::ui::menus
{
    // The title options' PROFILE, in place of its page: a new profile, loading and saving
    // one, each the game's (StartNewProfile, StartLoadProfile, StartSaveProfile), and
    // autosave, on or off with Left and Right (StartAutosaveSelect, from
    // FE_MemcardAutosaveOn), as the movie's BkMultiChoiceMenuButton and its BkValueList
    // do. Back returns to the options. See docs/native-menus.md.
    class FOUNDRY_API ProfileOptionsScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "ProfileOptions";

        explicit ProfileOptionsScene(PageScripts& scripts);

    protected:
        void prepare() override;
        void inputTaken(const fixes::layout::FrontEnd& frontEnd) override;

    private:
        // The autosave choice to on or off: its point lit, the other's out, and the game
        // told.
        void choose(bool on);

        Button* m_Autosave = nullptr;
        bool m_On = false;
    };
}
