#pragma once

#include <foundry/ui/mods/ModCatalog.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>

namespace foundry::ui::screens
{
    /// Installed mods, details and package confirmations on the current options movie.
    class FOUNDRY_API ModsScene final : public MenuPageScene
    {
    public:
        /// Takes a fresh snapshot of the selected packages.
        ///
        /// @param menu Parent front end.
        /// @param selection Preferred listing index.
        /// @param message Last package operation's result.
        /// @return Native mod list, including the runtime.
        static std::unique_ptr<PageScene> Make(options::OptionMenus menu, std::size_t selection = 0, std::string message = {});

    protected:
        /// Polls asynchronous package changes and supports quick toggling.
        ///
        /// @param frontEnd Active menu input.
        /// @return Whether to suppress ordinary navigation for this update.
        bool HandleInput(black::FrontEnd& frontEnd) override;

        /// Opens the selected entry or performs the displayed action.
        ///
        /// @param frontEnd Current front end.
        /// @param row Selected row.
        /// @return True when the selection took effect.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;

        /// Cancels a confirmation or returns to the prior list.
        ///
        /// @param frontEnd Current front end.
        /// @return True once a replacement is queued.
        bool GoBack(black::FrontEnd& frontEnd) override;

    private:
        /// Content of one page under MODS.
        enum class View
        {
            List,    ///< Installed packages and management actions.
            Details, ///< Metadata and dependency information.
            Import,  ///< Review proposed file updates.
            Restart  ///< Confirm restarting the game.
        };

        /// Shares one immutable listing across a visit to the details and confirmation pages.
        struct Listing
        {
            options::OptionMenus Menu; ///< Options menu to return to.
            mods::ModCatalog Catalog;  ///< Display snapshot without references to live mod code.
            std::uint64_t Revision;    ///< Manager revision at refresh.
            std::size_t Selected;      ///< Row to restore on return.
        };

        /// Constructs a native page for a view.
        ///
        /// @param design Resolved title, rows and prompts.
        /// @param snapshot Current catalog.
        /// @param mode How to interpret the rows.
        ModsScene(const MenuPageDesign& design, std::shared_ptr<Listing> snapshot, View mode);

        /// Shows mod information or a confirmation with NO initially selected.
        ///
        /// @param mode Child to show.
        /// @param lines Additional package changes for import confirmation.
        /// @return Whether navigation succeeded.
        bool Open(View mode, const std::vector<std::string>& lines = {});

        /// Applies a change through the manager, honoring dependency constraints.
        ///
        /// @param index Selected mod in the current snapshot.
        /// @return False for a protected or stale entry, or if saving failed.
        bool Toggle(std::size_t index);

        std::shared_ptr<Listing> listing; ///< Kept through the outgoing animation.
        View view;                        ///< Active page within MODS.
    };
}
