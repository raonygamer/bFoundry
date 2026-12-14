#pragma once

#include <foundry/ui/FrontEndPageRegistry.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>
#include <foundry/ui/screens/OptionsMenu.hpp>

namespace foundry::ui::screens
{
    /// Catalog-driven title and pause roots, sharing the game's page lifecycle.
    class FOUNDRY_API OptionsMenuScene final : public MenuPageScene
    {
    public:
        static constexpr std::string_view Movie = "optionsmenuxbox";          ///< FEMain's options movie.
        static constexpr std::string_view PauseMovie = "pausemenuoptionxbox"; ///< Options in PseMenu.

        /// Installs the two roots and the four original setup destinations.
        ///
        /// @param registry Runtime page registry.
        static void Install(FrontEndPageRegistry& registry);

        /// Builds a fresh entry list and publishes OptionsMenuBuilding.
        ///
        /// @param menu Active front end.
        /// @param selected ID to restore after visiting a child.
        /// @return Root scene reflecting all current registrations.
        static std::unique_ptr<PageScene> Make(options::OptionMenus menu = options::OptionMenus::Title, std::string_view selected = {});

        /// Starts the options film in the title front end only.
        ///
        /// @param frontEnd Front end loading the movie.
        void Prepare(black::FrontEnd& frontEnd) override;

        /// Creates the shared page design used for setup and nested pages.
        ///
        /// @param menu Active front end.
        /// @param title Caption of this page.
        /// @return Heading, ruler motion and common footer.
        static MenuPageDesign Design(options::OptionMenus menu, MenuLabel title);

    protected:
        /// Dispatches a page, catalog entry or contributed action.
        ///
        /// @param frontEnd Owner of the active movie.
        /// @param row Visible entry.
        /// @return Whether the destination accepted the press.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;

        /// Returns to PauseMenu or starts BLACK's autosave sequence.
        ///
        /// @param frontEnd Active front end.
        /// @return True once the game accepts the request.
        bool GoBack(black::FrontEnd& frontEnd) override;

    private:
        /// Builds the final layout after subscribers have edited its buttons.
        ///
        /// @param design Layout with the resolved captions and focus.
        /// @param menu Active menu.
        /// @param entries Buttons in display order.
        OptionsMenuScene(const MenuPageDesign& design, options::OptionMenus menu, std::vector<MenuButton> entries);

        options::OptionMenus menu;       ///< Determines the destination for Back.
        std::vector<MenuButton> buttons; ///< Button IDs and actions for this visit.
    };
}
