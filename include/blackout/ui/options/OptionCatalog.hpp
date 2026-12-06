#pragma once

#include <blackout/Export.hpp>

#include <blackout/fixes/FrontEndLayout.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace blackout::ui::options
{
    class FullscreenScene;
    struct OptionLayout;
    struct OptionPage;

    // One row of an options page: a setting the player changes with left and right, or
    // with a press. Its getter and setter are the feature's own, and run on the title's
    // thread, from the front end's update. Its label and value show as text in the language
    // shown: a key's text, or English text with the phrases the translations have.
    class BLACKOUT_API OptionRow
    {
    public:
        // On or off; a press, left or right turns it.
        static OptionRow toggle(std::string label, std::function<bool()> read, std::function<void(bool)> write);

        // A whole number from least to most, in steps of step, shown with unit after it.
        static OptionRow range(std::string label, std::int32_t least, std::int32_t most, std::int32_t step, std::string unit, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write);

        // One of names, by its index; left and right go round them, as a press goes on.
        static OptionRow choice(std::string label, std::vector<std::string> names, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write);

        // A value of the feature's own: value shows it, step(-1 or 1) changes it with left
        // and right, and press with a press; each returns whether it changed.
        static OptionRow custom(std::string label, std::function<std::string()> value, std::function<bool(int)> step, std::function<bool()> press);

        // Opens page, over the same game page, as a press does; Back returns.
        static OptionRow link(std::string label, std::shared_ptr<OptionPage> page);

        // Does what run does, as a press does.
        static OptionRow action(std::string label, std::function<void()> run);

        // The page a link opens, or null.
        OptionPage* linked() const noexcept;

        // Whether the row can change now: greyed out, and deaf to presses, where not.
        // Always where available is null.
        void setAvailable(std::function<bool()> available);
        bool available() const;

        // A page of the row's own settings, which the footer's SETTINGS opens while the row
        // has the focus, in place of APPLY: while it has rows and the row is available.
        void setDetails(std::shared_ptr<OptionPage> page);
        OptionPage* details() const;

        // Where the row is among its page's, the least first.
        std::int32_t order() const noexcept
        {
            return m_Order;
        }

        const std::string& label() const noexcept
        {
            return m_Label;
        }

        // The value as the row shows it.
        std::string value() const;

        // Left (direction -1) or right (1); whether the value changed.
        bool step(int direction);

        // A press; whether the value changed.
        bool press();

    private:
        struct Toggle
        {
            std::function<bool()> Read;
            std::function<void(bool)> Write;
        };

        struct Range
        {
            std::int32_t Least, Most, Step;
            std::string Unit;
            std::function<std::int32_t()> Read;
            std::function<void(std::int32_t)> Write;
        };

        struct Choice
        {
            std::vector<std::string> Names;
            std::function<std::int32_t()> Read;
            std::function<void(std::int32_t)> Write;
        };

        struct Custom
        {
            std::function<std::string()> Value;
            std::function<bool(int)> Step;
            std::function<bool()> Press;
        };

        struct Link
        {
            std::shared_ptr<OptionPage> Page;
        };

        struct Action
        {
            std::function<void()> Run;
        };

        using Kind = std::variant<Toggle, Range, Choice, Custom, Link, Action>;

        OptionRow(std::string label, Kind kind);

        friend struct OptionPage;

        std::string m_Label;
        Kind m_Kind;
        std::int32_t m_Order = 0;
        std::function<bool()> m_Available;
        std::shared_ptr<OptionPage> m_Details;
    };

    // Which of the game's options pages a page's entry is on.
    enum class OptionMenus : std::uint32_t
    {
        Title = 1,
        Pause = 2,
        Both = 3
    };

    // A page's commands, offered beside the menus' prompts: APPLY and DEFAULTS.
    enum class OptionCommand : std::uint8_t
    {
        Apply,
        Defaults
    };

    struct OptionAction
    {
        // Its label; the command is not offered without one.
        std::string Label;
        // Whether it can run now: dimmed where not. Always where null.
        std::function<bool()> Enabled;
        // Runs it: whether it changed anything, to keep.
        std::function<bool()> Run;
    };

    // A page of options, as an entry of the game's options menu, or a link, opens it.
    struct OptionPage
    {
        // Its entry's label and the page's title, in the menus' capitals.
        std::string Title;
        // In their order; rows of one order keep the order they were added in.
        std::vector<OptionRow> Rows;
        // Runs as the page closes, to keep what changed, and as another opens from it.
        std::function<void()> Closed;
        // Runs as the page opens, and as it shows again from a page it opened.
        std::function<void()> Opened;
        // Runs each frame the page shows, before its rows take the frame's press, with the
        // row focused and the press: true where the page takes the frame's press itself, as
        // while it waits for a key to bind, when the menus see none.
        std::function<bool(std::size_t row, fixes::layout::MenuInput input)> Command;
        // Its commands, by OptionCommand's order.
        std::array<OptionAction, 2> Actions;
        // The game page whose stock rows, by their index in its layout's Stock, the page
        // takes from it: over that page, they lead the page's rows and work as the game
        // has them, and that page's own list leaves them out.
        const OptionLayout* StockFrom = nullptr;
        std::vector<std::size_t> StockRows;
        // Where its entry is, as a page of the catalog's.
        OptionMenus Menus = OptionMenus::Both;
        // Listed, as an entry or a link, though it has no rows, as MOD SETTINGS and its
        // tabs are: choosing it then plays the game's error sound.
        bool Persistent = false;
        // Where its entry is among the catalog's, the least first; pages of one order keep
        // the order they were added in.
        std::int32_t Order = 0;
        // The full-screen scene its entry opens in place of its rows, as MODS does; it must
        // outlive the page. Such a page is Persistent.
        FullscreenScene* Scene = nullptr;

        // Adds row at order among the rows.
        void add(OptionRow row, std::int32_t order);
    };

    // The pages the options menu adds. Features and mods share a page by its id, each adding
    // its rows at their orders, and a page under another is a link among its rows rather than
    // an entry of the menu. Filled before the title runs; read on the title's thread after.
    class BLACKOUT_API OptionCatalog
    {
    public:
        // The page id names, made with title and order where it is new. Its entry is at the
        // least order any caller gave.
        std::shared_ptr<OptionPage> page(std::string_view id, std::string title, std::int32_t order = 0);

        // Shows the page child names under the page parent names, as a link labelled label at
        // order among its rows, rather than as an entry of the menu.
        void branch(std::string_view parent, std::string_view child, std::string label, std::int32_t order);

        // A mod's tab under MOD SETTINGS, titled title, by the mod's ID and the tab's own:
        // listed though it has no rows yet, at order among the tabs.
        std::shared_ptr<OptionPage> modTab(std::string_view mod, std::string_view tab, std::string title, std::int32_t order = 0);

        // Removes the mod's tabs and the links to them, as the mod stops: on the title's
        // thread, while the menus do not show them.
        void removeModTabs(std::string_view mod);

        // The pages with entries, in their order, the empty ones left out; links to empty
        // pages are left out of their pages' rows.
        std::span<OptionPage* const> entries();

        // The page id names, its links as entries() leaves them; null where there is none.
        OptionPage* find(std::string_view id);

        // Whether any page has been made.
        bool empty() const noexcept
        {
            return m_Pages.empty();
        }

        // The page whose links are rows of the title menu's CONTROLLER SETUP page, if any.
        void setControlSetup(std::shared_ptr<OptionPage> page);

        OptionPage* controlSetup() noexcept
        {
            return m_ControlSetup.get();
        }

    private:
        struct NamedPage
        {
            std::string ID;
            std::shared_ptr<OptionPage> Page;
        };

        struct Branch
        {
            std::string Parent;
            std::string Child;
            std::string Label;
            std::int32_t Order;
        };

        NamedPage* named(std::string_view id) noexcept;
        void link();

        std::vector<NamedPage> m_Pages;
        std::vector<Branch> m_Branches;
        std::vector<OptionPage*> m_Entries;
        bool m_Linked = false;
        std::shared_ptr<OptionPage> m_ControlSetup;
    };
}
