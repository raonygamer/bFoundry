#pragma once

#include <foundry/Export.hpp>

#include <foundry/events/EventBus.hpp>
#include <foundry/settings/Settings.hpp>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace foundry
{
    struct ModContext;
}

/// Pages, rows and bindings shared by the game's options menus and mods.
namespace foundry::ui::options
{
    struct OptionPage;
    class OptionRow;

    /// Determines how the menu displays a definition and whether it stores a value.
    enum class ModSettingKind : std::uint8_t
    {
        /// On or off switch.
        Toggle,
        /// Integer adjusted in fixed increments.
        Range,
        /// Entry selected from a named list.
        Choice,
        /// Invoke a callback when pressed.
        Action,
        /// A line of text.
        Status,
        /// A page of the rows that follow it, up to the next tab.
        Tab
    };

    /// Defines a row on a mod's settings page.
    ///
    /// Toggles store zero or one. Ranges store integers and choices store indices. Buttons, status lines and tabs
    /// hold no value.
    struct FOUNDRY_API ModSetting
    {
        /// Lowercase snake_case settings key or page identifier for a tab.
        std::string Key;
        /// Translation key or English caption.
        std::string Label;
        ModSettingKind Kind = ModSettingKind::Toggle; ///< Control to build for this definition.
        std::int32_t Default = 0;                     ///< Initial integer, toggle state or choice index.
        std::int32_t Minimum = 0;                     ///< First selectable value.
        std::int32_t Maximum = 1;                     ///< Inclusive upper bound before rounding to a step.
        std::int32_t Step = 1;                        ///< Positive distance between successive values.
        /// A choice's names, by its index.
        std::vector<std::string> Names;
        /// Shown after a number.
        std::string Suffix;

        /// Defines a switch stored as a flag.
        ///
        /// @param key Stable lowercase snake_case key.
        /// @param label Translation key or English caption.
        /// @param on Initial switch state.
        /// @return A row with values zero and one.
        static ModSetting Toggle(std::string key, std::string label, bool on = false);
        /// Defines a stepped integer setting.
        ///
        /// @param key Stable lowercase snake_case key.
        /// @param label Translation key or English caption.
        /// @param value Default integer.
        /// @param minimum First selectable integer.
        /// @param maximum Inclusive upper limit.
        /// @param step Increment from the minimum.
        /// @param suffix Text appended to the displayed number.
        /// @return A range with the upper bound raised to at least the minimum and step raised to at least one.
        static ModSetting Range(std::string key, std::string label, std::int32_t value, std::int32_t minimum, std::int32_t maximum, std::int32_t step = 1, std::string suffix = {});
        /// Defines a setting stored by position in a list.
        ///
        /// @param key Stable lowercase snake_case key.
        /// @param label Translation key or English caption.
        /// @param names Labels in choice order.
        /// @param chosen Default zero-based index.
        /// @return A row spanning the supplied indices, limited to zero when empty.
        static ModSetting Choice(std::string key, std::string label, std::vector<std::string> names, std::int32_t chosen = 0);
        /// Defines a button that calls the mod on activation.
        ///
        /// @param key Stable lowercase snake_case key.
        /// @param label Translation key or English caption.
        /// @return A row with no stored value.
        static ModSetting Action(std::string key, std::string label);
        /// Defines a line of text supplied by the mod.
        ///
        /// @param key Stable lowercase snake_case key.
        /// @param label Translation key or English caption.
        /// @return A read-only row with no stored value.
        static ModSetting Status(std::string key, std::string label);
        /// Groups the following rows up to the next tab on a separate page.
        ///
        /// @param key Stable lowercase snake_case key.
        /// @param label Translation key or English caption.
        /// @return A link definition on the mod page, omitted if its group has no rows.
        static ModSetting Tab(std::string key, std::string label);

        /// Tests whether this row participates in persistence.
        ///
        /// @return True for toggles, ranges and choices.
        bool IsKept() const noexcept
        {
            return Kind != ModSettingKind::Action && Kind != ModSettingKind::Status && Kind != ModSettingKind::Tab;
        }

        /// Clamps a value to the range and rounds down to an available step.
        ///
        /// @param value Requested integer.
        /// @return The resulting value measured from Minimum.
        std::int32_t Nearest(std::int32_t value) const noexcept;
        /// Moves through the allowed values, wrapping at both ends.
        ///
        /// @param value Requested integer.
        /// @param direction Signed step count, typically -1 for left or 1 for right.
        /// @return Value after rounding the starting value down to a step and applying the offset.
        std::int32_t Stepped(std::int32_t value, int direction) const noexcept;
    };

    /// Optional callbacks indexed by position in the mod's definition list.
    ///
    /// @note The page queries displayed rows on the title's thread. Any callback may be empty.
    struct ModSettingHooks
    {
        /// Text for a row, empty to use its standard caption.
        std::function<std::string(std::size_t index)> Describe;
        /// Returns whether the row can change now, dimming it when false.
        std::function<bool(std::size_t index)> Available;
        /// Receives a pressed button's definition index.
        std::function<void(std::size_t index)> Activate;
        /// Action progress in the value column, or a negative result to display its caption.
        std::function<float(std::size_t index)> Progress;
    };

    /// Binds rows on shared pages or a MOD SETTINGS tab backed by settings.json in the mod's data directory.
    ///
    /// @note Create in the mod's Start and destroy by Stop. Values can be read from any thread while the page
    ///       lives. Call Set and Restore on the title's thread.
    class FOUNDRY_API ModSettingsPage
    {
    public:
        /// Receives a definition index on the title's thread after its stored value changes.
        using Listener = std::function<void(std::size_t index)>;

        /// Reads saved settings, registers the mod tab and builds its rows and nonempty child tabs.
        ///
        /// @param context Mod ID and data directory for registration and storage.
        /// @param title Caption for the mod tab.
        /// @param definitions Rows in display order, including all tab markers.
        /// @param listener Optional notification after a value changes.
        /// @param settingHooks Optional display and activation callbacks retained by the page.
        ModSettingsPage(const ModContext& context, std::string title, std::vector<ModSetting> definitions, Listener listener = {}, ModSettingHooks settingHooks = {});
        /// Loads settings without creating a MOD SETTINGS entry.
        /// @param context Mod identity and data directory.
        /// @param definitions Rows addressable by index on one or more pages.
        /// @param listener Notification after a setting changes.
        /// @param settingHooks Optional status and action callbacks.
        ModSettingsPage(const ModContext& context, std::vector<ModSetting> definitions, Listener listener = {}, ModSettingHooks settingHooks = {});
        /// Builds a bound row for a shared page. The catalog removes it with this settings object.
        /// @param index Index of a single control in the definitions.
        /// @return Bound control. Throws std::out_of_range for an invalid index.
        OptionRow MakeRow(std::size_t index);
        /// Builds a bound row whose traversal order can depend on available choices.
        /// @param index Control in the stored definitions.
        /// @param next Returns the next stored value for the current value and direction.
        /// @return Bound control with the same ownership and persistence as MakeRow(index).
        OptionRow MakeRow(std::size_t index, std::function<std::int32_t(std::int32_t, int)> next);
        /// Binds a value and a separate persistent enable flag to one control.
        /// Confirmation switches the flag. A direction restores an inactive value before further steps.
        /// @param index Range or choice definition.
        /// @param enabled Toggle definition. Its value does not affect the stored range or choice.
        /// @return Bound control. Throws std::invalid_argument on incompatible definitions.
        OptionRow MakeSwitchableRow(std::size_t index, std::size_t enabled);
        /// Builds a nested page with child tabs for a range of definitions.
        /// @param title Caption of the link and destination.
        /// @param first First definition to include.
        /// @param end One past the last definition.
        /// @return Owned link. Throws std::out_of_range for an invalid range.
        OptionRow MakeLink(std::string title, std::size_t first, std::size_t end);

        /// Displays an explanation before the first visit to a mod page in the title or pause menu.
        /// @param page Destination that owns the notice.
        /// @param key Boolean preference in this mod's settings, independent of its configurable rows.
        /// @param message Localizable text for the warning.
        /// @return Keep the subscription until the page or this settings owner is destroyed.
        events::EventBus::Subscription WarnOnce(const OptionPage& page, std::string key, std::string message);
        /// Removes the mod's tabs before their callbacks can outlive the mod.
        ~ModSettingsPage();
        /// Keeps the registered callbacks tied to their original page.
        ModSettingsPage(const ModSettingsPage&) = delete;
        /// Prevents replacing definitions underneath registered rows.
        ModSettingsPage& operator=(const ModSettingsPage&) = delete;

        /// Reads one setting atomically from any thread.
        ///
        /// @param index Zero-based definition index.
        /// @return Current integer or zero for an invalid index.
        std::int32_t Value(std::size_t index) const noexcept;

        /// Reads a toggle or tests another setting for a nonzero value.
        ///
        /// @param index Zero-based definition index.
        /// @return False for zero or an invalid index.
        bool IsEnabled(std::size_t index) const noexcept
        {
            return Value(index) != 0;
        }

        /// Updates the settings file in memory and publishes a value rounded down to a valid step.
        ///
        /// The page saves on close and notifies listeners only when a value changes.
        ///
        /// @param index Zero-based definition index.
        /// @param value Requested integer.
        /// @return True for a stored setting, including unchanged values. False for a missing or non-value row.
        bool Set(std::size_t index, std::int32_t value);

        /// Applies every stored setting's default and saves the file.
        void Restore();
        /// Resets a group of settings without touching sibling pages.
        /// @param first First definition in the group.
        /// @param end Exclusive upper bound, limited to the definition count.
        void Restore(std::size_t first, std::size_t end);

    private:
        friend struct OptionPage;
        /// Builds a tab tree in declaration order.
        /// @param page Parent page.
        /// @param first First row to include.
        /// @param end One past the last row.
        void Populate(OptionPage& page, std::size_t first, std::size_t end);
        /// Populates a page with rows bound to the mod.
        ///
        /// @param page Destination page.
        /// @param first First definition to include.
        /// @param end One past the last definition.
        void AddRows(OptionPage& page, std::size_t first, std::size_t end);
        /// Publishes a normalized value and calls the listener only if it changed.
        ///
        /// @param index Zero-based definition index.
        /// @param value Normalized setting.
        void Apply(std::size_t index, std::int32_t value);

        std::vector<ModSetting> settings;                    ///< Definitions in the order used for all callback indices.
        bool registeredTab = false;                          ///< Only the automatic constructor registers a MOD SETTINGS tab.
        Listener changed;                                    ///< Optional notification after publishing a setting.
        ModSettingHooks hooks;                               ///< Mod-specific descriptions, availability tests and button actions.
        Settings file;                                       ///< Per-mod settings persisted when closing or restoring.
        std::string section;                                 ///< Mod ID shared by the file section and menu registration.
        std::unique_ptr<std::atomic<std::int32_t>[]> values; ///< Independently readable integers indexed by definition.
    };
}
