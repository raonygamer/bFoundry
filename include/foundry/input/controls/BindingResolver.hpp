#pragma once

#include <foundry/input/controls/Chord.hpp>
#include <foundry/input/controls/GamepadLayout.hpp>

#include <foundry/host/Input.hpp>

namespace foundry::input
{
    class KeyboardMapping;

    /// Complete controller assignments in title action order.
    using ButtonMap = std::array<ButtonMask, GamepadLayout::Count>;
    /// Optional additional action for each of the eight touch gestures. Console digits or qualified mod IDs.
    using GestureBindings = std::array<std::string, static_cast<unsigned>(PadInput::Count) - static_cast<unsigned>(PadInput::Tap)>;
    /// Physical buttons and gestures in one controller report.
    using ButtonSet = std::bitset<static_cast<unsigned>(PadInput::Count)>;

    /// A poll's desktop actions and any controls claimed by mods.
    struct DesktopActions
    {
        std::uint32_t Actions = 0; ///< Bits in KeyboardLayout order.
        KeyMask Consumed;          ///< Inputs intercepted by an enabled action.
    };

    /// Resolves overlapping chords on one physical device. A short tap on a shared key still gets one poll.
    /// @tparam Mask Physical inputs on that device.
    template <class Mask>
    class ChordGate
    {
    public:
        /// @param down Inputs pressed now.
        /// @param prefixes Buttons which could start a chord.
        /// @param now Monotonic sample time.
        void Begin(Mask down, Mask prefixes, std::chrono::steady_clock::time_point now) noexcept
        {
            const Mask fresh = down & ~current;
            current = down;
            locked &= down;
            used.reset();
            tapped = pending & ~down;
            pending &= down & prefixes;
            if (now >= deadline)
                pending.reset();
            const Mask defer = fresh & prefixes;
            if (defer.any() && pending.none())
                deadline = now + std::chrono::milliseconds(55);
            pending |= defer;
            previous = groups;
            groups = {};
        }

        /// Accept a complete chord before checking any shorter bindings.
        /// @param combination Physical set, with at least two members.
        /// @param size Cardinality of @p combination.
        /// @return Whether the chord owns all its inputs for this report.
        bool Match(Mask combination, unsigned size) noexcept
        {
            if ((current & combination) != combination || (used & combination).any())
                return false;
            // Dropping a member of a larger chord must not start a smaller one.
            if ((locked & combination) == combination && (previous[size - 2] & combination) != combination)
                return false;
            groups[size - 2] |= combination;
            pending &= ~combination;
            locked |= combination;
            used |= combination;
            return true;
        }

        /// @return Buttons still eligible for an ordinary one-key binding.
        Mask Singles() const noexcept
        {
            return (current | tapped) & ~(pending | locked | used);
        }

        /// @param single Single control assigned to a mod.
        /// @param owner Whether this action held it last poll.
        /// @return Whether the action owns this press, including a continuing hold.
        bool Single(Mask single, bool owner) noexcept
        {
            if (single.none() || (used & single).any())
                return false;
            if ((single & Singles()).none() && (!owner || (single & current).none()))
                return false;
            Claim(single);
            return true;
        }

        /// @return Inputs a deferred or captured action must withhold from a passthrough report.
        Mask Blocked() const noexcept
        {
            return pending | locked | used;
        }

        /// @param assignment Mod binding that must not leak back to the title before release.
        void Claim(Mask assignment) noexcept
        {
            used |= assignment;
            locked |= assignment & current;
        }

    private:
        Mask current;                                        ///< Inputs held at the last poll.
        Mask pending;                                        ///< Ambiguous new presses during the chord window.
        Mask tapped;                                         ///< Buffered singles released during the window.
        Mask locked;                                         ///< Inputs held through a context change or a partially released chord.
        Mask used;                                           ///< Inputs reserved in this poll.
        std::array<Mask, ChordLimit - 1> groups = {};        ///< Current complete chords by size.
        std::array<Mask, ChordLimit - 1> previous = {};      ///< Previous complete chords by size.
        std::chrono::steady_clock::time_point deadline = {}; ///< End of the short chord window.
    };

    /// Resolves mod and title assignments together. Each console port owns independent release state.
    class FOUNDRY_API BindingResolver
    {
    public:
        /// @param keys Desktop state, only for the first port.
        /// @param mapping Keyboard layout, null for a controller-only poll.
        /// @param pad Physical buttons and analog pressure, replaced by the mapped report.
        /// @param bindings Controller assignments, null for an unmodified report except mod captures.
        /// @param extra Paddle, click and gesture state.
        /// @param mods Whether this is a live first-port gameplay sample.
        /// @param now Current monotonic time.
        /// @param shortcuts Optional extra bindings for single gestures.
        /// @return Desktop actions to merge with the pad.
        DesktopActions Filter(const DesktopKeys* keys, const KeyboardMapping* mapping, foundry::host::ControllerPad& pad, const ButtonMap* bindings, ButtonMask extra, bool mods, std::chrono::steady_clock::time_point now, const GestureBindings* shortcuts = nullptr) noexcept;

        /// @param mapping Desktop layout.
        /// @param playing Whether wheel input is available.
        /// @param menu Whether to reserve Delete.
        /// @param consumed Controls owned by other actions.
        /// @return Matching actions for a standalone keyboard or menu poll.
        static std::uint32_t Keyboard(const KeyboardMapping& mapping, bool playing, bool menu, const KeyMask& consumed);

        /// @param pad Physical controller.
        /// @param threshold Minimum analog pressure.
        /// @return Pressed physical buttons in GamepadLayout order.
        static ButtonMask Pressed(const foundry::host::ControllerPad& pad, std::uint8_t threshold) noexcept;

    private:
        ChordGate<KeyMask> desktop;   ///< Keyboard and mouse release state.
        ChordGate<ButtonSet> gamepad; ///< Local controller release state.
    };
}
