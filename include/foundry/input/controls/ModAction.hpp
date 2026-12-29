#pragma once

#include <foundry/input/controls/Chord.hpp>

#include <foundry/host/Input.hpp>

#include <bitset>
#include <mutex>
#include <vector>

namespace foundry
{
    class Settings;
}

namespace foundry::input
{
    class BindingResolver;

    /// One mod's held action on the local player's keyboard and physical controller.
    /// Keep it alive while the mod runs. Destruction withdraws both bindings before unloading the mod.
    class FOUNDRY_API ModAction final
    {
    public:
        /// A copy safe to display after the contributing mod stops.
        struct Binding
        {
            std::string Label;        ///< Qualified translation key.
            KeyCode Key = 0;          ///< Desktop control, zero for none.
            std::int32_t Button = -1; ///< Physical GamepadLayout button, negative for none.
        };

        /// Registers an action and restores its saved bindings.
        ///
        /// @param store Runtime settings used by the input pages.
        /// @param mod Manifest ID.
        /// @param name Stable action ID within the mod.
        /// @param defaults Initial label and controls.
        ModAction(Settings& store, std::string_view mod, std::string_view name, Binding defaults);

        /// Registers an action with a compound controller default.
        /// @param store Runtime settings.
        /// @param mod Manifest ID.
        /// @param name Stable action ID.
        /// @param defaults Label and desktop default.
        /// @param buttons Simultaneous pad buttons, replacing the single button in @p defaults.
        ModAction(Settings& store, std::string_view mod, std::string_view name, Binding defaults, ButtonMask buttons);
        /// Removes the action from polling and the binding pages.
        ~ModAction();

        /// Chooses when the action owns its bindings. Release is swallowed if the context ends mid-press.
        ///
        /// @param active True while the mod can use the action.
        void SetActive(bool active) noexcept
        {
            enabled.store(active, std::memory_order_relaxed);
        }

        /// Tests the last gameplay poll without querying the host.
        ///
        /// @return True while either assigned control is pressed and this action is active.
        bool IsHeld() const noexcept
        {
            return enabled.load(std::memory_order_relaxed) && held.load(std::memory_order_relaxed);
        }

        /// Lists the bindings for either options page.
        ///
        /// @return Registered actions in load order.
        static std::vector<Binding> GetBindings();

        /// Devices sustaining the same action during the most recent poll.
        struct Sources
        {
            bool Desktop;    ///< Keyboard, mouse or wheel.
            bool Controller; ///< Buttons or gesture shortcuts.
        };

        /// @return Active devices from a single poll. A long hold can distinguish changing devices from continuous input.
        Sources GetSources() const noexcept
        {
            const unsigned active = enabled.load(std::memory_order_relaxed) ? sources.load(std::memory_order_relaxed) : 0;
            return { (active & 1u) != 0, (active & 2u) != 0 };
        }

        /// Read the current bindings without taking controls away from a menu.
        /// This is independent of gameplay polling and does not change IsHeld().
        /// @param keys Desktop controls, or null while entering text.
        /// @param buttons Held buttons and gestures from the active controller.
        /// @return Which devices have a complete assignment held right now.
        Sources Sample(const DesktopKeys* keys, ButtonMask buttons) const noexcept;

        /// Reads one assignment for a displayed row.
        ///
        /// @param index Index in GetBindings().
        /// @return Assigned keyboard code, zero if missing.
        static KeyCode GetKey(std::size_t index);
        /// Reads one assignment for a displayed row.
        ///
        /// @param index Index in GetBindings().
        /// @return Assigned button, -1 if missing.
        static std::int32_t GetButton(std::size_t index);

        /// @param index Live action index.
        /// @return Complete desktop assignment, empty for none.
        static KeyChord GetKeys(std::size_t index);
        /// @param index Live action index.
        /// @return Persistent mod and action IDs for gesture settings.
        static std::string GetID(std::size_t index);
        /// @param index Live action index.
        /// @return Complete controller assignment, zero for none.
        static ButtonMask GetButtons(std::size_t index);
        /// @param index Live action index.
        /// @param chord Simultaneous desktop inputs.
        static void SetKeys(std::size_t index, KeyChord chord);
        /// @param index Live action index.
        /// @param buttons Simultaneous controller inputs.
        static void SetButtons(std::size_t index, ButtonMask buttons);
        /// @param button Extra control to test.
        /// @return Whether any enabled mod uses that input.
        static bool Uses(PadInput button);

        /// Releases gameplay actions while a menu or another window owns input.
        static void Suspend() noexcept;
        /// Changes one desktop binding, ignoring a withdrawn row.
        ///
        /// @param index Index in GetBindings().
        /// @param key New key or zero to clear.
        static void SetKey(std::size_t index, KeyCode key);
        /// Changes one physical binding, ignoring a withdrawn row.
        ///
        /// @param index Index in GetBindings().
        /// @param button Physical button or -1 to clear.
        static void SetButton(std::size_t index, std::int32_t button);
        /// Restores one device's defaults.
        ///
        /// @param keyboard True for keyboard and mouse, false for the controller.
        static void Reset(bool keyboard);

        /// Polls before the first port's remapping. No mod code runs inside the filter.
        ///
        /// @param keys Available desktop source or null.
        /// @param pad Physical controller report, with consumed presses removed on return.
        /// @param playing False when menus or other input owners take precedence.
        /// @return Keys to exclude from the built-in bindings for this poll.
        static KeyMask Filter(const DesktopKeys* keys, foundry::host::ControllerPad& pad, bool playing) noexcept;

    private:
        friend class BindingResolver;

        /// Runtime assignments are kept with the registry so existing mods keep their object layout.
        struct Registration
        {
            ModAction* Owner;         ///< Live action, protected by Mutex.
            KeyChord Keys;            ///< Desktop binding.
            ButtonMask Buttons;       ///< Controller binding.
            ButtonMask Defaults;      ///< Controller reset value.
            std::string ID;           ///< Stable manifest ID and action name.
            bool KeyOwned = false;    ///< Preserve single-key ownership until release.
            bool ButtonOwned = false; ///< Preserve single-button ownership until release.
        };

        /// Writes one assignment into the runtime document.
        ///
        /// @param keyboard True for the key, false for the button.
        /// @param registration Live assignment for this action.
        void Store(bool keyboard, Registration& registration);

        Settings& settings;                    ///< Document saved by the input pages.
        std::string section;                   ///< Input namespace for this mod.
        std::string id;                        ///< Action within that namespace.
        Binding original;                      ///< Defaults supplied by the mod.
        Binding binding;                       ///< Current assignments.
        std::atomic<bool> enabled = true;      ///< Gameplay context chosen by the mod.
        std::atomic<bool> held = false;        ///< Latest combined input state.
        std::atomic<std::uint8_t> sources = 0; ///< Desktop and gamepad ownership published together.

        static std::mutex Mutex;                  ///< Serializes registration, input and menu edits.
        static std::vector<Registration> Actions; ///< Live registrations for the runtime's first port.
    };
}
