#pragma once

#include <foundry/black/FrontEnd.hpp>
#include <foundry/events/Event.hpp>

#include <cstddef>
#include <optional>
#include <string_view>

/// Synchronous menu events on the title thread. References are valid only during dispatch.
namespace foundry::ui::screens
{
    class MenuPageScene;

    /// Reports each transition of the start prompt once, after the game accepts it.
    class StartPromptChanged final : public events::EventOf<StartPromptChanged>
    {
    public:
        static constexpr std::string_view Name = "foundry.menu.start-prompt"; ///< Event bus key.

        /// Current input phase of the start prompt.
        enum class Stage
        {
            Listening,      ///< Player selection is active.
            CheckingProfile ///< The player confirmed and the game started its profile check.
        };

        Stage Current = Stage::Listening; ///< Phase just entered.
    };

    /// Reports a change of selection after keyboard, controller or pointer navigation.
    class MenuFocusChanged final : public events::EventOf<MenuFocusChanged>
    {
    public:
        static constexpr std::string_view Name = "foundry.menu.focus-changed"; ///< Event bus key.

        /// Describes one move in display order.
        ///
        /// @param movie Current front end movie.
        /// @param scene Menu containing the rows.
        /// @param previous Row losing focus.
        /// @param current Row gaining focus.
        MenuFocusChanged(std::string_view movie, MenuPageScene& scene, std::size_t previous, std::size_t current) noexcept :
            Movie(movie),
            Scene(scene),
            Previous(previous),
            Current(current)
        {
        }

        const std::string_view Movie; ///< Owning movie, also for nested pages.
        MenuPageScene& Scene;         ///< Menu whose nodes can be updated.
        const std::size_t Previous;   ///< Previous display index.
        const std::size_t Current;    ///< New display index.
    };

    /// Offers a menu command before the page acts, after mapping pointer gestures to controls.
    ///
    /// @note Set Consumed when handling the command. Later subscribers should respect it. Use the
    ///       front end's Open to request a page, never destroy the active scene during dispatch.
    class MenuCommand final : public events::EventOf<MenuCommand>
    {
    public:
        static constexpr std::string_view Name = "foundry.menu.command"; ///< Event bus key.

        /// Borrows the active menu and command.
        ///
        /// @param frontEnd Game state accepting page requests.
        /// @param scene Menu receiving the press.
        /// @param input Direction, Confirm, Back or None for a footer shortcut.
        /// @param row Focused display index when the page has selectable rows.
        /// @param shortcut Clicked action after the standard three prompts.
        MenuCommand(black::FrontEnd& frontEnd, MenuPageScene& scene, black::MenuInput input, std::optional<std::size_t> row, std::optional<std::size_t> shortcut) noexcept :
            FrontEnd(frontEnd),
            Scene(scene),
            Input(input),
            Row(row),
            Shortcut(shortcut)
        {
        }

        black::FrontEnd& FrontEnd;                 ///< Current movie and page navigation.
        MenuPageScene& Scene;                      ///< Active native menu.
        const black::MenuInput Input;              ///< Normalized command.
        const std::optional<std::size_t> Row;      ///< Display index after pointer targeting.
        const std::optional<std::size_t> Shortcut; ///< Footer action, if clicked.
        bool Consumed = false;                     ///< Suppress default handling and its sound.
    };

    /// Reports the result of the default Confirm or Back action, including refusals.
    class MenuActionFinished final : public events::EventOf<MenuActionFinished>
    {
    public:
        static constexpr std::string_view Name = "foundry.menu.action-finished"; ///< Event bus key.

        /// Captures the result before the game consumes any queued navigation.
        ///
        /// @param command Press that invoked the action.
        /// @param accepted Whether the menu accepted the action.
        MenuActionFinished(const MenuCommand& command, bool accepted) noexcept :
            Command(command),
            Accepted(accepted)
        {
        }

        const MenuCommand& Command; ///< Original press and active scene.
        const bool Accepted;        ///< Whether the action succeeded.
    };
}
