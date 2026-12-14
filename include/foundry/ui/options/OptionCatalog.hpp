#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/FrontEnd.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace foundry::events
{
    class EventBus;
}

namespace foundry::ui::options
{
    /// Which of the game's options pages a page's entry is on.
    enum class OptionMenus : std::uint32_t
    {
        /// Offer on the title menu.
        Title = 1,
        /// Offer on the pause menu.
        Pause = 2,
        Both = 3 ///< Offer in both menus.
    };

    struct OptionPage;
    class ModSettingsPage;

    /// A menu row backed by a feature's own getters and actions.
    ///
    /// Labels and values can be translation keys or English text whose phrases are translated for display.
    ///
    /// @note Callbacks run on the title's thread during front end updates. Check IsAvailable before sending
    ///       input.
    class FOUNDRY_API OptionRow
    {
    public:
        OptionMenus Menus = OptionMenus::Both; ///< Where this control is offered.
        /// Optional progress in the value column. A negative result selects ordinary text.
        std::function<float()> Progress;
        bool PlaysChangeSound = false; ///< Successful edits supply their own feedback. Rejections still use the menu's error cue.

        /// Checks the placement of the row and its destination.
        ///
        /// @param menu Active front end.
        /// @return True if the row belongs in this menu, even when disabled.
        bool IsVisible(OptionMenus menu) const noexcept;

        /// Creates an on/off switch.
        ///
        /// @param label Translation key or English caption.
        /// @param read Required getter for the current value.
        /// @param write Required setter for the new value.
        /// @return A row toggled by either direction or a press.
        static OptionRow Toggle(std::string label, std::function<bool()> read, std::function<void(bool)> write);

        /// Creates a bounded integer control that steps from its lower limit.
        ///
        /// @param label Translation key or English caption.
        /// @param least Inclusive minimum.
        /// @param most Inclusive maximum, raised to the minimum if smaller.
        /// @param step Increment, raised to one if smaller.
        /// @param unit Suffix for the displayed number.
        /// @param read Required getter for the current value.
        /// @param write Required setter for the new value.
        /// @return A row displaying the current value followed by its unit.
        static OptionRow Range(std::string label, std::int32_t least, std::int32_t most, std::int32_t step, std::string unit, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write);

        /// Creates a list with wraparound selection.
        ///
        /// @param label Translation key or English caption.
        /// @param names Labels in zero-based index order.
        /// @param read Required getter for the current value.
        /// @param write Required setter for the new value.
        /// @return A row whose press advances to the next name.
        static OptionRow Choice(std::string label, std::vector<std::string> names, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write);

        /// Delegates display and input to feature callbacks.
        ///
        /// @param label Translation key or English caption.
        /// @param value Optional formatter for the current value.
        /// @param step Optional callback receiving -1 or 1 and reporting a change.
        /// @param press Optional callback reporting whether confirmation acted.
        /// @return A row ignoring inputs for which no callback is supplied.
        static OptionRow Custom(std::string label, std::function<std::string()> value, std::function<bool(int)> step, std::function<bool()> press);

        /// Opens a nested page over the same game menu.
        ///
        /// @param label Translation key or English caption.
        /// @param page Shared destination of the link.
        /// @return A link from which Back returns to this page.
        static OptionRow Link(std::string label, std::shared_ptr<OptionPage> page);

        /// Creates a button that runs a command on a press.
        ///
        /// @param label Translation key or English caption.
        /// @param run Optional command invoked on confirmation.
        /// @return An action without a displayed value.
        static OptionRow Action(std::string label, std::function<void()> run);

        /// Checks whether the row opens another page.
        ///
        /// @return Borrowed destination, null for a non-link or missing page.
        OptionPage* GetLinked() const noexcept;

        /// Controls whether the menu dims the row and skips its input.
        ///
        /// @param availability Stored predicate, empty for always available.
        void SetAvailable(std::function<bool()> availability);
        /// Evaluates the current input policy.
        ///
        /// @return True if no predicate is installed or it accepts input.
        bool IsAvailable() const;

        /// Associates a page for the SETTINGS footer prompt in place of APPLY.
        ///
        /// @param page Shared page to offer while focused, or null to remove.
        void SetDetails(std::shared_ptr<OptionPage> page);
        /// Checks whether to reserve space for a context-sensitive SETTINGS command.
        ///
        /// @return True for a populated destination, even when this control is disabled.
        bool HasDetails() const noexcept;

        /// Checks whether the menu can offer SETTINGS.
        ///
        /// @return Borrowed nonempty detail page, or null when missing, empty or unavailable.
        OptionPage* GetDetails() const;

        /// @return True when confirmation switches a setting while directions edit its value.
        bool HasToggle() const noexcept
        {
            return switchable;
        }

        /// Reads the sorting priority assigned by the page.
        ///
        /// @return Insertion priority, lowest first.
        std::int32_t GetOrder() const noexcept
        {
            return order;
        }

        /// Reads the caption before localization.
        ///
        /// @return The row's stored key or English label.
        const std::string& GetLabel() const noexcept
        {
            return label;
        }

        /// Formats the current value for localization.
        ///
        /// @return Text or key, empty for a link, action, invalid index or missing custom formatter.
        std::string GetValue() const;

        /// @return True for a value which accepts directional adjustments.
        bool CanStep() const noexcept;

        /// Sends a left or right press to the control.
        ///
        /// @param direction Positive to advance, otherwise move back.
        /// @return True when a built-in control writes a value or the custom step accepts it. False at a range
        ///         limit, with fewer than two choices or without directional input.
        bool Step(int direction);

        /// Invokes an action, toggles a switch, advances a choice or calls the custom press handler.
        ///
        /// @return True for actions, toggles and accepted changes. False for ranges, links and unhandled presses.
        bool Press();

    private:
        /// Bindings for a binary switch.
        struct ToggleRow
        {
            std::function<bool()> Read;      ///< Current state supplied by the feature.
            std::function<void(bool)> Write; ///< Applies the inverted state.
        };

        /// Integer limits and callbacks for a bounded control.
        struct RangeRow
        {
            std::int32_t Least,                      ///< Inclusive lower bound.
                Most,                                ///< Inclusive upper bound.
                Step;                                ///< Positive increment from the lower bound.
            std::string Unit;                        ///< Suffix displayed beside the number.
            std::function<std::int32_t()> Read;      ///< Supplies the current integer, including values between steps.
            std::function<void(std::int32_t)> Write; ///< Receives the next bounded value.
        };

        /// Ordered alternatives and bindings for a cyclic selection.
        struct ChoiceRow
        {
            std::vector<std::string> Names;          ///< Captions indexed by the value supplied by the feature.
            std::function<std::int32_t()> Read;      ///< Current zero-based choice.
            std::function<void(std::int32_t)> Write; ///< Applies the wrapped index.
        };

        /// Feature-defined presentation and input behavior.
        struct CustomRow
        {
            std::function<std::string()> Value; ///< Optional formatter for the current state.
            std::function<bool(int)> Step;      ///< Optional directional action accepting -1 or 1.
            std::function<bool()> Press;        ///< Optional confirmation action reporting whether it handled the press.
        };

        /// Navigation to a nested page.
        struct LinkRow
        {
            std::shared_ptr<OptionPage> Page; ///< Destination retained for the lifetime of the link.
        };

        /// Button with no editable value.
        struct ActionRow
        {
            std::function<void()> Run; ///< Optional command invoked when pressed.
        };

        /// Behavior and data specific to one control.
        using Kind = std::variant<ToggleRow, RangeRow, ChoiceRow, CustomRow, LinkRow, ActionRow>;

        /// Stores the row's caption and bindings.
        ///
        /// @param caption Translation key or English label.
        /// @param content Control-specific state.
        OptionRow(std::string caption, Kind content);

        /// Allows the containing page to assign insertion order.
        friend struct OptionPage;
        friend class ModSettingsPage;
        ModSettingsPage* contributor = nullptr; ///< Saves this setting on close and removes it before unload.
        friend class OptionCatalog;

        bool generated = false;  ///< Link owned by the catalog's branch resolution pass.
        bool switchable = false; ///< Confirmation changes the enable flag independently of the value.

        std::string label;                   ///< Caption before translation.
        Kind kind;                           ///< Active control and its bindings.
        std::int32_t order = 0;              ///< Sorting priority assigned on insertion.
        std::function<bool()> available;     ///< Optional predicate for menu input.
        std::shared_ptr<OptionPage> details; ///< Optional nested settings for the focused row.
    };

    /// Commands offered beside the menu prompts.
    enum class OptionCommand : std::uint8_t
    {
        /// Commit changes made on this page.
        Apply,
        Defaults ///< Restore the page's original settings.
    };

    /// Footer command with a label, availability and handler.
    struct OptionAction
    {
        /// Command caption, empty to omit the command.
        std::string Label;
        /// Optional predicate to dim an unavailable command, defaulting to enabled.
        std::function<bool()> Enabled;
        /// Returns whether the action changed anything to persist.
        std::function<bool()> Run;
    };

    /// A page of options, as an entry of the game's options menu, or a link, opens it.
    struct FOUNDRY_API OptionPage
    {
        /// Its entry's label and the page's title, in the menus' capitals.
        std::string Title;
        /// Rows sorted by priority with ties in insertion order.
        std::vector<OptionRow> Rows;
        /// Runs as the page closes, to keep what changed, and as another opens from it.
        std::function<void()> Closed;
        /// Runs as the page opens, and as it shows again from a page it opened.
        std::function<void()> Opened;
        /// Receives the focused index and input each frame before the rows. Return true to consume the press, for
        /// example while waiting for a key binding.
        std::function<bool(std::size_t row, black::MenuInput input)> Command;
        /// Its commands, by OptionCommand's order.
        std::array<OptionAction, 2> Actions;
        /// Where its entry is, as a page of the catalog's.
        OptionMenus Menus = OptionMenus::Both;
        /// Keeps an empty entry visible, including MOD SETTINGS before the first contribution.
        bool Persistent = false;
        /// Entry priority, with lower values first and ties in registration order.
        std::int32_t Order = 0;

        /// Checks whether this page has an entry in the current menu.
        ///
        /// @param menu Active front end.
        /// @return True for persistent pages or pages with at least one visible row.
        bool IsVisible(OptionMenus menu) const noexcept;

        /// Checks whether the page contains a visible setting or a populated tab.
        ///
        /// @param menu Active front end.
        /// @return True if the page offers content in this menu, independent of persistence.
        bool HasRows(OptionMenus menu) const noexcept;

        /// Inserts a row after existing rows at the same priority.
        ///
        /// @param row Row to transfer to the page.
        /// @param order Priority, lowest first.
        void Add(OptionRow row, std::int32_t order);
        /// Flushes each contributor's settings before calling the page's own close handler.
        void Close();
    };

    /// Combines features' and mods' rows on shared pages and links nested pages under their parents.
    ///
    /// @note Populate before the title runs. Read on the title's thread and remove a mod's pages only while they
    ///       are out of use.
    class FOUNDRY_API OptionCatalog
    {
    public:
        /// Associates user interactions with an optional event bus.
        ///
        /// @param bus Runtime bus or null for a standalone catalog.
        explicit OptionCatalog(events::EventBus* bus = nullptr) noexcept :
            events(bus)
        {
        }

        /// Returns the stable key for a named page.
        ///
        /// @param page Page to identify.
        /// @return Borrowed key until the next registration, empty for an anonymous child.
        std::string_view GetID(const OptionPage& page) const noexcept;

        /// Relinks branches and entry points after editing pages in place.
        void Refresh();

        /// Finds or creates a shared page, keeping the lowest priority supplied.
        ///
        /// @param id Stable page identifier.
        /// @param title Entry caption for a newly created page.
        /// @param order Proposed priority, lowest first.
        /// @return Shared page with its original title.
        std::shared_ptr<OptionPage> Page(std::string_view id, std::string title, std::int32_t order = 0);

        /// Registers a child as a link within its parent and omits it from the top-level entries.
        ///
        /// @param parent Containing page ID.
        /// @param child Nested page ID.
        /// @param label Link caption.
        /// @param order Link priority among the parent's rows.
        void Branch(std::string_view parent, std::string_view child, std::string label, std::int32_t order);

        /// Gets or creates a persistent tab under MOD SETTINGS, listed even when empty.
        ///
        /// @param mod Owning mod's ID.
        /// @param tab Tab identifier local to the mod.
        /// @param title Caption for a new page and link.
        /// @param order Priority among mod tabs.
        /// @return Shared page identified by the mod and tab.
        std::shared_ptr<OptionPage> ModTab(std::string_view mod, std::string_view tab, std::string title, std::int32_t order = 0);

        /// Removes a mod's registered tabs and links when it stops.
        ///
        /// @note Call on the title's thread while these pages are hidden.
        /// @param mod Owning mod's ID.
        void RemoveModTabs(std::string_view mod);
        /// Removes only one settings object's rows from shared pages.
        /// @param contributor Owner whose callbacks must no longer be reachable.
        void RemoveRows(const ModSettingsPage& contributor);

        /// Resolves pending branches and orders the top-level entries.
        ///
        /// @return Borrowed list until the next rebuild. Empty pages and links are omitted unless persistent.
        std::span<OptionPage* const> GetEntries();

        /// Resolves pending links and searches all pages.
        ///
        /// @param id Registered page identifier.
        /// @return Borrowed page including nested or empty pages, null if unknown.
        OptionPage* Find(std::string_view id);

        /// Checks whether any page has been registered.
        ///
        /// @return True if there are no pages, including nested ones.
        bool IsEmpty() const noexcept
        {
            return pages.empty();
        }

    private:
        /// Registration shared across contributors.
        struct NamedPage
        {
            std::string ID;                   ///< Unique lookup key within the catalog.
            std::shared_ptr<OptionPage> Page; ///< Page retained by the registration.
        };

        /// Deferred link between two page IDs.
        struct PageBranch
        {
            std::string Parent; ///< Page to receive the link.
            std::string Child;  ///< Page to omit from top-level entries.
            std::string Label;  ///< Link caption in the parent.
            std::int32_t Order; ///< Position among the parent's rows.
        };

        /// Looks up a registration without resolving branches.
        ///
        /// @param id Registered page identifier.
        /// @return Borrowed registration until the catalog changes, or null if unknown.
        NamedPage* Named(std::string_view id) noexcept;

        friend class OptionNavigator;
        events::EventBus* events;         ///< Receives interactions while the runtime is running.
        std::vector<NamedPage> pages;     ///< Registrations in creation order.
        std::vector<PageBranch> branches; ///< Links to resolve after contributors populate the pages.
        std::vector<OptionPage*> entries; ///< Cached top-level pages in display order.
        bool linked = false;              ///< Whether the cached entries reflect the registered pages and branches.
    };
}
