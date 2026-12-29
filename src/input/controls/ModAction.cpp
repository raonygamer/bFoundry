#include <foundry/input/controls/ModAction.hpp>

#include <foundry/input/controls/BindingResolver.hpp>
#include <foundry/input/controls/GamepadLayout.hpp>
#include <foundry/settings/Settings.hpp>

#include <algorithm>

namespace foundry::input
{
    std::mutex ModAction::Mutex;
    std::vector<ModAction::Registration> ModAction::Actions;

    ModAction::ModAction(Settings& store, std::string_view mod, std::string_view name, Binding defaults) :
        ModAction(store, mod, name, defaults, ButtonBit(defaults.Button))
    {
    }

    ModAction::ModAction(Settings& store, std::string_view mod, std::string_view name, Binding defaults, ButtonMask buttons) :
        settings(store),
        section("input_" + std::string(mod)),
        id(name),
        original(std::move(defaults)),
        binding(original)
    {
        if (!ValidButtons(buttons))
            buttons = 0;
        const auto saved = settings.Text(section, id + "_key", DesktopKeys::Name(original.Key));
        const auto key = KeyChord::Parse(saved);
        const auto legacy = static_cast<int>(settings.Integer(section, id + "_button", original.Button, -1, GamepadLayout::Count - 1));
        const ButtonMask fallback = legacy < 0 && original.Button < 0 ? buttons : ButtonBit(legacy);
        const auto mask = static_cast<ButtonMask>(settings.Integer(section, id + "_buttons", fallback, 0, AllButtons));
        Registration entry = { this, key, mask, buttons, std::string(mod) + "/" + id };
        if (!saved.empty() && !key.Size())
        {
            entry.Keys = { { original.Key } };
            Store(true, entry);
        }
        if (!ValidButtons(mask))
        {
            entry.Buttons = fallback;
            Store(false, entry);
        }
        binding.Key = entry.Keys.Size() == 1 ? entry.Keys.Parts.front() : 0;
        binding.Button = std::has_single_bit(entry.Buttons) ? std::countr_zero(entry.Buttons) : -1;
        std::scoped_lock lock(Mutex);
        Actions.push_back(entry);
    }

    ModAction::~ModAction()
    {
        std::scoped_lock lock(Mutex);
        std::erase_if(Actions, [this](const auto& entry)
        {
            return entry.Owner == this;
        });
    }

    std::vector<ModAction::Binding> ModAction::GetBindings()
    {
        std::scoped_lock lock(Mutex);
        std::vector<Binding> result;
        result.reserve(Actions.size());
        for (const auto& entry : Actions)
            result.push_back(entry.Owner->binding);
        return result;
    }

    ModAction::Sources ModAction::Sample(const DesktopKeys* keys, ButtonMask buttons) const noexcept
    {
        KeyChord chord;
        ButtonMask required;
        {
            std::scoped_lock lock(Mutex);
            const auto entry = std::ranges::find(Actions, this, &Registration::Owner);
            if (entry == Actions.end())
                return {};
            chord = entry->Keys;
            required = entry->Buttons;
        }
        const bool desktop = keys && chord.Size() && std::ranges::all_of(chord.Parts, [keys](KeyCode key)
        {
            return !key || keys->Held(key);
        });
        return { desktop, required && (buttons & required) == required };
    }

    KeyCode ModAction::GetKey(std::size_t index)
    {
        std::scoped_lock lock(Mutex);
        return index < Actions.size() ? Actions[index].Owner->binding.Key : 0;
    }

    std::int32_t ModAction::GetButton(std::size_t index)
    {
        std::scoped_lock lock(Mutex);
        return index < Actions.size() ? Actions[index].Owner->binding.Button : -1;
    }

    std::string ModAction::GetID(std::size_t index)
    {
        std::scoped_lock lock(Mutex);
        return index < Actions.size() ? Actions[index].ID : std::string();
    }

    KeyChord ModAction::GetKeys(std::size_t index)
    {
        std::scoped_lock lock(Mutex);
        return index < Actions.size() ? Actions[index].Keys : KeyChord();
    }

    ButtonMask ModAction::GetButtons(std::size_t index)
    {
        std::scoped_lock lock(Mutex);
        return index < Actions.size() ? Actions[index].Buttons : 0;
    }

    bool ModAction::Uses(PadInput button)
    {
        std::scoped_lock lock(Mutex);
        return std::ranges::any_of(Actions, [button](const auto& entry)
        {
            return (entry.Buttons & ButtonBit(button)) && entry.Owner->enabled.load(std::memory_order_relaxed);
        });
    }

    void ModAction::Store(bool keyboard, Registration& registration)
    {
        if (keyboard)
        {
            binding.Key = registration.Keys.Size() == 1 ? registration.Keys.Parts.front() : 0;
            settings.SetText(section, id + "_key", registration.Keys.Text());
            registration.KeyOwned = false;
        }
        else
        {
            binding.Button = std::has_single_bit(registration.Buttons) ? std::countr_zero(registration.Buttons) : -1;
            settings.SetInteger(section, id + "_button", binding.Button < 16 ? binding.Button : -1);
            settings.SetInteger(section, id + "_buttons", registration.Buttons);
            registration.ButtonOwned = false;
        }
        sources.store(0, std::memory_order_relaxed);
        held.store(false, std::memory_order_relaxed);
    }

    void ModAction::SetKey(std::size_t index, KeyCode key)
    {
        SetKeys(index, { { key } });
    }

    void ModAction::SetKeys(std::size_t index, KeyChord chord)
    {
        std::scoped_lock lock(Mutex);
        if (index >= Actions.size() || (chord.Parts != KeyChord().Parts && chord.Mask().none()))
            return;
        for (auto code : chord.Parts)
            if (code && DesktopKeys::Name(code).empty())
                return;
        auto& entry = Actions[index];
        entry.Keys = chord;
        entry.Owner->Store(true, entry);
    }

    void ModAction::SetButton(std::size_t index, std::int32_t button)
    {
        if (button == -1 || ButtonBit(button))
            SetButtons(index, ButtonBit(button));
    }

    void ModAction::SetButtons(std::size_t index, ButtonMask buttons)
    {
        std::scoped_lock lock(Mutex);
        if (index < Actions.size() && ValidButtons(buttons))
        {
            auto& entry = Actions[index];
            entry.Buttons = buttons;
            entry.Owner->Store(false, entry);
        }
    }

    void ModAction::Reset(bool keyboard)
    {
        std::scoped_lock lock(Mutex);
        for (auto& entry : Actions)
        {
            if (keyboard)
                entry.Keys = { { entry.Owner->original.Key } };
            else
                entry.Buttons = entry.Defaults;
            entry.Owner->Store(keyboard, entry);
        }
    }

    void ModAction::Suspend() noexcept
    {
        std::scoped_lock lock(Mutex);
        for (auto& entry : Actions)
        {
            entry.KeyOwned = entry.ButtonOwned = false;
            entry.Owner->sources.store(0, std::memory_order_relaxed);
            entry.Owner->held.store(false, std::memory_order_relaxed);
        }
    }

    KeyMask ModAction::Filter(const DesktopKeys* keys, foundry::host::ControllerPad& pad, bool playing) noexcept
    {
        // Standalone consumers use the same matching and release rules as the title.
        static thread_local BindingResolver Resolver;
        if (!playing)
        {
            Suspend();
            Resolver = {};
            return {};
        }
        return Resolver.Filter(keys, nullptr, pad, nullptr, 0, playing, std::chrono::steady_clock::now()).Consumed;
    }
}
