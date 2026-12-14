#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>

#include <optional>

/// Registration and interaction events for the shared options catalog.
namespace foundry::ui::options
{
    /// Offers the populated catalog to contributors after startup, before linking the final tree.
    class OptionCatalogBuilding final : public events::EventOf<OptionCatalogBuilding>
    {
    public:
        static constexpr std::string_view Name = "foundry.options.building"; ///< Startup event name.

        /// Borrows the runtime's catalog for registration.
        ///
        /// @param catalog Destination of shared pages, links and mod tabs.
        explicit OptionCatalogBuilding(OptionCatalog& catalog) noexcept :
            Catalog(catalog)
        {
        }

        OptionCatalog& Catalog; ///< Same catalog used by the player and developer menus.
    };

    /// Reports a successful edit or action through an option navigator. Opening a link is navigation.
    class OptionActivated final : public events::EventOf<OptionActivated>
    {
    public:
        static constexpr std::string_view Name = "foundry.option.activated"; ///< Activation event name.

        /// Identifies the affected control. Exactly one of row and command is present.
        ///
        /// @param page Source page, borrowed for the dispatch.
        /// @param row Index in the catalog, independent of display order.
        /// @param command Footer action if no row was pressed.
        /// @param direction Signed step, zero for confirmation.
        OptionActivated(const OptionPage& page, std::optional<std::size_t> row, std::optional<OptionCommand> command, int direction) noexcept :
            Page(page),
            Row(row),
            Command(command),
            Direction(direction)
        {
        }

        const OptionPage& Page;                     ///< Page holding the updated value.
        const std::optional<std::size_t> Row;       ///< Index for a row interaction.
        const std::optional<OptionCommand> Command; ///< Page command, if any.
        const int Direction;                        ///< Step requested by the player.
    };
}
