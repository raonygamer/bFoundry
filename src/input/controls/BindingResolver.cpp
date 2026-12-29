#include <foundry/input/controls/BindingResolver.hpp>

#include <foundry/input/controls/ModAction.hpp>
#include <foundry/input/keyboard/KeyboardMapping.hpp>

#include <algorithm>

namespace foundry::input
{
    namespace
    {
        /// @param physical Source controller.
        /// @param button Physical switch index, including gesture impulses.
        /// @return Original analog travel or full pressure for a digital press.
        std::uint8_t Pressure(const foundry::host::ControllerPad& physical, unsigned button) noexcept
        {
            return button < 8 ? physical.Analog[button] : 255;
        }

        /// @param output Title report.
        /// @param action Console button index.
        /// @param pressure Magnitude after mapping.
        void Assign(foundry::host::ControllerPad& output, unsigned action, std::uint8_t pressure) noexcept
        {
            if (action < 8)
                output.Analog[action] = pressure;
            else if (pressure >= 32)
                output.Buttons |= static_cast<std::uint16_t>(1u << (action - 8));
        }

        /// @param chord Desktop chord whose members to test.
        /// @param keys Physical input.
        /// @param sampled Keys already checked for this poll.
        /// @param down Keys held this poll.
        void Collect(const KeyChord& chord, const DesktopKeys& keys, KeyMask& sampled, KeyMask& down) noexcept
        {
            for (auto code : chord.Parts)
            {
                if (!code)
                    break;
                if (!sampled[code])
                {
                    down[code] = keys.Held(code);
                    sampled.set(code);
                }
            }
        }
    }

    ButtonMask BindingResolver::Pressed(const foundry::host::ControllerPad& pad, std::uint8_t threshold) noexcept
    {
        auto mask = static_cast<ButtonMask>(pad.Buttons & 0xffu) << 8;
        for (unsigned i = 0; i < pad.Analog.size(); ++i)
            if (pad.Analog[i] >= threshold)
                mask |= ButtonBit(i);
        return mask;
    }

    std::uint32_t BindingResolver::Keyboard(const KeyboardMapping& mapping, bool playing, bool menu, const KeyMask& consumed)
    {
        const auto layout = mapping.GetSnapshot();
        KeyMask sampled = consumed;
        KeyMask down;
        if (menu)
            sampled.set(keys::Delete);
        if (!playing)
            sampled.set(keys::WheelUp).set(keys::WheelDown);
        for (const auto& alternatives : *layout)
            for (const auto& chord : alternatives)
                Collect(chord, mapping.keys, sampled, down);
        ChordGate<KeyMask> gate;
        gate.Begin(down, {}, {});
        std::uint32_t actions = 0;
        for (unsigned size = ChordLimit; size > 0; --size)
        {
            for (unsigned i = 0; i < layout->size(); ++i)
            {
                for (const auto& chord : (*layout)[i])
                {
                    if (chord.Size() != size)
                        continue;
                    if (size == 1 ? gate.Singles()[chord.Parts.front()] : gate.Match(chord.Mask(), size))
                        actions |= 1u << i;
                }
            }
        }
        return actions;
    }

    DesktopActions BindingResolver::Filter(const DesktopKeys* keys, const KeyboardMapping* mapping, foundry::host::ControllerPad& pad, const ButtonMap* bindings, ButtonMask extra, bool mods, std::chrono::steady_clock::time_point now, const GestureBindings* shortcuts) noexcept
    {
        const auto layout = mapping && keys ? mapping->GetSnapshot() : nullptr;
        KeyMask sampled;
        KeyMask down;
        KeyMask possible;
        unsigned largest = 1;
        const auto collect = [&](const KeyChord& chord)
        {
            if (!keys || !chord.Parts.front())
                return;
            Collect(chord, *keys, sampled, down);
            if (chord.Parts[1])
            {
                possible |= chord.Mask();
                largest = std::max(largest, chord.Size());
            }
        };
        if (layout)
            for (const auto& alternatives : *layout)
                for (const auto& chord : alternatives)
                    collect(chord);
        ButtonMask prefixes = 0;
        const auto include = [&](ButtonMask mask)
        {
            if (mask && !std::has_single_bit(mask))
            {
                prefixes |= mask;
                largest = std::max(largest, static_cast<unsigned>(std::popcount(mask)));
            }
        };
        if (bindings)
            for (auto mask : *bindings)
                include(mask);
        const auto physical = pad;
        const ButtonMask pressed = Pressed(physical, 32) | extra;
        if (bindings)
        {
            pad.Analog = {};
            pad.Buttons = 0;
        }
        std::unique_lock lock(ModAction::Mutex, std::defer_lock);
        if (mods)
        {
            lock.lock();
            for (const auto& entry : ModAction::Actions)
            {
                const bool enabled = entry.Owner->enabled.load(std::memory_order_relaxed);
                if (enabled || entry.KeyOwned)
                    collect(entry.Keys);
                if (enabled)
                    include(entry.Buttons);
            }
        }
        desktop.Begin(down, possible, now);
        gamepad.Begin(pressed, prefixes, now);
        DesktopActions result;
        ButtonMask assignedGestures = 0;
        for (unsigned size = largest; size > 0; --size)
        {
            if (mods)
            {
                for (auto& entry : ModAction::Actions)
                {
                    auto& action = *entry.Owner;
                    const bool enabled = action.enabled.load(std::memory_order_relaxed);
                    if (size == largest)
                        entry.KeyOwned = entry.KeyOwned && entry.Keys.Size() == 1;
                    if (entry.Keys.Size() == size)
                    {
                        const auto mask = entry.Keys.Mask();
                        entry.KeyOwned = enabled && (size == 1 ? desktop.Single(mask, entry.KeyOwned) : desktop.Match(mask, size));
                        if (entry.KeyOwned)
                            result.Consumed |= mask;
                    }
                    if (static_cast<unsigned>(std::popcount(entry.Buttons)) == size)
                    {
                        const ButtonSet mask = entry.Buttons;
                        entry.ButtonOwned = enabled && (size == 1 ? gamepad.Single(mask, entry.ButtonOwned) : gamepad.Match(mask, size));
                    }
                    if (size == 1)
                    {
                        if (!enabled || !entry.Keys.Size())
                            entry.KeyOwned = false;
                        if (!enabled || !entry.Buttons)
                            entry.ButtonOwned = false;
                    }
                }
            }
            if (layout)
            {
                for (unsigned i = 0; i < layout->size(); ++i)
                {
                    for (const auto& chord : (*layout)[i])
                    {
                        if (chord.Size() != size)
                            continue;
                        if (size == 1 ? desktop.Singles()[chord.Parts.front()] : desktop.Match(chord.Mask(), size))
                            result.Actions |= 1u << i;
                    }
                }
            }
            if (!bindings)
                continue;
            for (unsigned i = 0; i < bindings->size(); ++i)
            {
                const auto mask = (*bindings)[i];
                if (static_cast<unsigned>(std::popcount(mask)) != size)
                    continue;
                if (size > 1)
                {
                    if (!gamepad.Match(mask, size))
                        continue;
                    std::uint8_t pressure = 255;
                    for (auto bits = mask; bits; bits &= bits - 1)
                        pressure = std::min(pressure, Pressure(physical, std::countr_zero(bits)));
                    Assign(pad, i, pressure);
                }
                else
                {
                    const auto source = std::countr_zero(mask);
                    if (gamepad.Singles()[source])
                    {
                        Assign(pad, i, pressed & mask ? Pressure(physical, source) : 255);
                        assignedGestures |= mask & Gestures;
                    }
                    else if (source < 8 && !gamepad.Blocked()[source] && !(pressed & mask))
                        Assign(pad, i, physical.Analog[source]);
                }
            }
        }
        // A shortcut supplements the original button. A chord or a primary gesture takes priority.
        const ButtonMask gestures = shortcuts ? (gamepad.Singles().to_ulong() & Gestures & ~assignedGestures) : 0;
        const auto target = [&](ButtonMask bits) -> std::string_view
        {
            return (*shortcuts)[std::countr_zero(bits) - static_cast<unsigned>(PadInput::Tap)];
        };
        for (auto bits = gestures; bits; bits &= bits - 1)
        {
            const auto id = target(bits);
            if (id.size() == 1)
            {
                const auto action = GamepadLayout::Buttons.find(id.front());
                if (action != std::string_view::npos)
                    Assign(pad, static_cast<unsigned>(action), 255);
            }
        }
        if (mods)
        {
            for (const auto& entry : ModAction::Actions)
            {
                auto& action = *entry.Owner;
                bool controller = entry.ButtonOwned;
                for (auto bits = gestures; bits && !controller; bits &= bits - 1)
                    controller = target(bits) == entry.ID && action.enabled.load(std::memory_order_relaxed);
                const auto sources = static_cast<std::uint8_t>(entry.KeyOwned | (controller << 1));
                action.sources.store(sources, std::memory_order_relaxed);
                action.held.store(sources != 0, std::memory_order_relaxed);
            }
        }
        if (!bindings)
        {
            const auto blocked = gamepad.Blocked().to_ulong();
            for (unsigned bit = 0; bit < 8; ++bit)
                if (blocked & ButtonBit(bit))
                    pad.Analog[bit] = 0;
            pad.Buttons &= static_cast<std::uint16_t>(~(blocked >> 8));
        }
        return result;
    }
}
