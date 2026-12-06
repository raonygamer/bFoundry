#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace foundry::ui::menus
{
    // The mission select, in place of its page: the map of the missions, its points the
    // levels open (FELevelUnlocked1 to 8), Left and Right going between them; the map
    // travels to the one in focus and lights its point, and the game shows its name and
    // rating (LevelSelect). It opens on the level last played, where one is (its flag 2).
    // Confirm goes on to the difficulty, Back to the title menu. Its map is the movie's
    // BkValueList and BkValuePoint; its button, BkMenuList's. See docs/native-menus.md.
    class FOUNDRY_API MissionModeSelectScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "MissionModeSelect";
        static constexpr std::size_t LevelCount = 8;

        explicit MissionModeSelectScene(PageScripts& scripts);

    protected:
        void prepare() override;
        void inputTaken(const fixes::layout::FrontEnd& frontEnd) override;

    private:
        // A level's point, from 0, as BkValuePoint's.
        struct Point
        {
            bool Open = false;
            std::optional<std::size_t> Left;
            std::optional<std::size_t> Right;
        };

        // SelectMapPage: the map travels to level's page, its point lit as it arrives.
        void selectPage(std::size_t level);
        // ChangePage: lights the page's point, as the map stops on it.
        void changePage();
        // SetFocusPoint, and a move along the map's links: the focus to level, its page
        // selected and the game told (CallMoveFunction).
        void focusPoint(std::size_t level);

        std::array<Point, LevelCount> m_Points{};
        std::optional<std::size_t> m_Active;
        // The page the map is on or going to, and the point it lights there.
        std::optional<std::size_t> m_Page;
    };
}
