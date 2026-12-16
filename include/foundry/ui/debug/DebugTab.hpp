#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

/// Native title-thread tools and mod extensions.
namespace foundry::ui::debug
{
    /// A mod owns its registration from Start through Stop. Construct and destroy on
    /// the title thread. The workspace keeps only IDs and copies of the visible rows.
    class FOUNDRY_API DebugTab
    {
    public:
        using Key = std::uint32_t;         ///< Stable row ID within a page.
        using Path = std::span<const Key>; ///< Subtab keys from the root to the selected page.

        /// Native controls available to an extension.
        enum class Kind
        {
            Subtab, ///< Push this row's key on the navigation path.
            Action, ///< Run on confirmation.
            Adjust, ///< Accept directional input and confirmation.
            Info    ///< Display only.
        };

        /// One item in the searchable, scrollable list.
        struct Row
        {
            Key ID;            ///< Unique within its parent.
            Kind Control;      ///< Input behaviour.
            std::string Label; ///< Left caption.
            std::string Value; ///< Right caption.
        };

        /// Owned snapshot of the selected subtab.
        struct Page
        {
            std::string Notice;    ///< Navigation hints or live status.
            std::vector<Row> Rows; ///< Ordered controls.
        };

        /// @param caption Short launcher label.
        explicit DebugTab(std::string caption);
        /// Remove the registration before unloading the owning mod.
        virtual ~DebugTab();
        DebugTab(const DebugTab&) = delete;
        DebugTab& operator=(const DebugTab&) = delete;

        /// @param path Selected subtab keys, empty at the root.
        /// @return Current controls, including an empty page when data is unavailable.
        virtual Page Describe(Path path) const = 0;
        /// @param path Current subtab keys.
        /// @param row Selected action or adjustable value.
        /// @param direction Minus one for left, one for right, zero for confirm.
        /// @return Whether the edit succeeded.
        virtual bool Change(Path path, Key row, int direction) = 0;

        /// Mark displayed values or page structure stale after an external change.
        void Refresh() noexcept;
        /// @return Current content generation.
        std::uint64_t GetRevision() const noexcept;
        /// @return Short name of the window.
        const std::string& GetCaption() const noexcept;
        /// @return Registration slots. Unloaded mods leave null entries.
        static std::span<DebugTab* const> Registered() noexcept;

    private:
        std::string title;          ///< Copied mod label.
        std::size_t slot;           ///< Never rebound while windows can still hold its ID.
        std::uint64_t revision = 1; ///< Content generation, independent of other tabs.
    };
}
