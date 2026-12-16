#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <foundry/ui/screens/TitleMenu.hpp>

/// Events emitted while constructing native options pages on the title thread.
namespace foundry::ui::screens
{
    /// Offers the visible catalog entries before the options root lays them out.
    class OptionsMenuBuilding final : public events::EventOf<OptionsMenuBuilding>
    {
    public:
        static constexpr std::string_view Name = "foundry.options-menu.building"; ///< Root event name.

        /// Borrows the root's buttons for one synchronous dispatch.
        ///
        /// @param menu Title or pause menu.
        /// @param buttons Reorderable page entries. An empty action opens the catalog page of the same ID.
        /// @param focus Row returning from a child.
        OptionsMenuBuilding(options::OptionMenus menu, std::vector<MenuButton>& buttons, std::size_t focus) noexcept :
            Menu(menu),
            Buttons(buttons),
            Focus(focus)
        {
        }

        const options::OptionMenus Menu;  ///< Active front end.
        std::vector<MenuButton>& Buttons; ///< Display order for this visit.
        std::size_t Focus;                ///< Initial selection, clamped by the menu.
    };

    /// Asks for a notice before displaying an options page, or reports its explicit acknowledgement.
    class OptionPageNotice final : public events::EventOf<OptionPageNotice>
    {
    public:
        static constexpr std::string_view Name = "foundry.option-page.notice"; ///< Notice event name.

        /// @param page Destination of this visit.
        /// @param accepted True only when the user presses I UNDERSTAND.
        explicit OptionPageNotice(const options::OptionPage& page, bool accepted = false) noexcept :
            Page(page),
            Accepted(accepted)
        {
        }

        const options::OptionPage& Page; ///< Destination owned by the catalog.
        const bool Accepted;             ///< Whether to acknowledge the displayed message.
        std::string Message;             ///< Leave empty to open normally.
    };

    /// Offers a page's visible row order after its Opened callback and before constructing its scene.
    class OptionPageBuilding final : public events::EventOf<OptionPageBuilding>
    {
    public:
        static constexpr std::string_view Name = "foundry.option-page.building"; ///< Leaf event name.

        /// Borrows the definition and editable row order for this visit.
        ///
        /// @param menu Title or pause menu.
        /// @param page Catalog definition, including mod contributions.
        /// @param rows Indexes into Page.Rows. Reorder or omit indexes to customize this view.
        /// @param focus Initial display index.
        OptionPageBuilding(options::OptionMenus menu, const options::OptionPage& page, std::vector<std::size_t>& rows, std::size_t focus) noexcept :
            Menu(menu),
            Page(page),
            Rows(rows),
            Focus(focus)
        {
        }

        const options::OptionMenus Menu; ///< Active front end.
        const options::OptionPage& Page; ///< Settings owned by their contributors.
        std::vector<std::size_t>& Rows;  ///< Display order independent of the underlying callbacks.
        std::size_t Focus;               ///< Preferred display index.
    };
}
