#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <array>
#include <chrono>
#include <cstddef>
#include <string_view>
#include <vector>

namespace foundry::i18n
{
    class Captions;
}

namespace foundry::ui::options
{
    class OptionCatalog;
    class OptionRow;
    struct OptionPage;
}

namespace foundry::ui::menus
{
    // Where the options menus are, between the pages the front end shows: the runtime's
    // pages open over the game's options page, each showing it again, and the row each
    // was opened from. Kept by the runtime.
    struct OptionsNavigation
    {
        struct Opened
        {
            options::OptionPage* Page = nullptr;
            // The row focused on it, as a page opened from it shows.
            std::size_t Focus = 0;
        };

        // The pages open, the first opened from the menu's own rows.
        std::vector<Opened> Pages;
        // The menu's own row focused, as one of the pages opened from it shows.
        std::size_t Focus = 0;
        // Whether the options page shows again for the pages, rather than as the front end
        // came to it.
        bool Reloading = false;
        // How far the pause menu's window over the world is open, 0 to 1, and when it last
        // moved, as the page shows again under it.
        float Preview = 0.f;
        std::chrono::steady_clock::time_point PreviewMoved;
    };

    // The options menus, the title menu's (OptionsMenuXbox) and the pause menu's
    // (PauseMenuOptionXbox), in place of their pages: the movie's frame, title and prompts,
    // its own rows hidden, and the runtime's rows in their place (parts::MenuRow), pinned to
    // where the movie moves its first row. The menu's rows are the catalog's pages on it,
    // and on the title's, PROFILE, the game's ProfileOptions. A page's row opens it: the
    // options page shows again for it, its title in the page's, and Back returns to the
    // row it was opened from. A page's rows show their values, which Left and Right change
    // and Confirm presses; links open their pages the same way. Rows that cannot change now
    // are greyed and take no presses. The rows scroll with the focus within the page's
    // window. Back leaves the menu as the page's script does: the title's saves the
    // settings (StartAutosaveSettings), the pause menu's returns to it. See
    // docs/native-menus.md.
    class FOUNDRY_API OptionsScene : public MenuScene
    {
    public:
        enum class Menu : std::uint8_t
        {
            Title,
            Pause
        };

        // The pages it stands in for, as the front end loads them.
        static constexpr std::string_view TitleMovie = "OptionsMenuXbox";
        static constexpr std::string_view PauseMovie = "PauseMenuOptionXbox";

        // catalog, navigation and captions outlive it.
        OptionsScene(PageScripts& scripts, Menu menu, options::OptionCatalog& catalog, OptionsNavigation& navigation, const i18n::Captions& captions);

        void frontEndUpdate(fixes::layout::FrontEnd& frontEnd) override;

    protected:
        void prepare() override;
        void released() override;

    private:
        // A row: its widget, its button, and the page's row it shows, if any.
        struct Row
        {
            widgets::Widget* Widget = nullptr;
            MenuScene::Button* Pressed = nullptr;
            options::OptionRow* Option = nullptr;
        };

        // The page shown, or null for the menu's own rows.
        options::OptionPage* page() const noexcept;
        void addMenuRows();
        void addPageRows(options::OptionPage& page);
        Row& addRow(std::string label);
        // Opens page from the row focused, showing the options page again.
        bool open(options::OptionPage& page);
        // Back from the page shown to the one it was opened from.
        void close();
        void reload();
        std::size_t focusedRow() const noexcept;
        // Places the rows in their window, shows the values and reveals the rows.
        void place();
        // Opens the pause menu's page over the world while a page shown previews the
        // picture, DISPLAY's or GRAPHICS', or closes it.
        void preview();
        // UTF-8 for a label or value: a key's text, or the game's string for "$NAME".
        std::string text(std::string_view label) const;
        // The page's commands (options::OptionCommand), right of BACK: shown, dimmed, and
        // run as their keys or buttons are pressed. Whether one ran or opened a page.
        bool runCommands(const fixes::layout::FrontEnd& frontEnd);

        Menu m_Menu;
        options::OptionCatalog& m_Catalog;
        OptionsNavigation& m_Navigation;
        const i18n::Captions& m_Captions;
        // Hangs the rows from where the movie has its first row.
        widgets::Widget* m_List = nullptr;
        std::vector<Row> m_Rows;
        // The first row in the window.
        std::size_t m_First = 0;
        // Whether Back left the menu.
        bool m_BackedOut = false;
        // The commands' prompts (parts::Prompt), by OptionCommand's order, and whether each
        // one's key or button was held, which runs it as it goes down.
        std::array<widgets::Widget*, 2> m_Commands{};
        std::array<bool, 2> m_CommandHeld = { true, true };
    };
}
