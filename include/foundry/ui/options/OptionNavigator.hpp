#pragma once

#include <foundry/ui/options/OptionCatalog.hpp>

namespace foundry::ui::options
{
    /// One title-thread visit to the option catalog, including page entry, binding capture and saving.
    class FOUNDRY_API OptionNavigator
    {
    public:
        /// Opens at the list of categories.
        ///
        /// @param source Catalog which must outlive this visit.
        explicit OptionNavigator(OptionCatalog& source) noexcept;
        /// Finishes the active page before releasing the visit.
        ~OptionNavigator();
        /// An active visit has a single owner.
        OptionNavigator(const OptionNavigator&) = delete;
        /// An active visit has a single owner.
        OptionNavigator& operator=(const OptionNavigator&) = delete;

        /// @return The active page or null at the root, including after an owner removes a page.
        OptionPage* GetPage();
        /// Opens a registered category or a linked page, closing the current page first.
        ///
        /// @param page Nonempty destination from the catalog.
        /// @return True if the destination is reachable and opened.
        bool Open(OptionPage* page);
        /// Returns to the parent and runs its opening callback.
        ///
        /// @return False at the root.
        bool Back();
        /// Saves the active page and drops the path without reopening ancestors.
        void Close();
        /// Offers a frame to the active page, including frames with no new button press.
        ///
        /// @param row Focused row index or the row count when no row has focus.
        /// @param command Input available to the page.
        /// @return True when the page took the input.
        bool Command(std::size_t row, black::MenuInput command);
        /// Activates a row or steps it in either direction.
        ///
        /// @param index Row index within the current page.
        /// @param direction Negative for left, positive for right, zero for confirmation.
        /// @return True if a value changed, an action ran or a page opened.
        bool Change(std::size_t index, int direction);
        /// Invokes a page action such as Apply or Defaults when available.
        ///
        /// @param command Action to invoke.
        /// @return True if the handler ran and reported a change.
        bool Run(OptionCommand command);

    private:
        /// Tests ownership without dereferencing a potentially removed page.
        ///
        /// @param parent Source of the link, null at the catalog root.
        /// @param child Destination being tested.
        /// @return True for a page that still belongs to its parent.
        bool Contains(OptionPage* parent, const OptionPage* child);

        OptionCatalog& catalog;        ///< Catalog which owns the root entries.
        std::vector<OptionPage*> path; ///< Links to validate before dispatching callbacks.
    };
}
