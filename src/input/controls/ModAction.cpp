#include <foundry/input/controls/ModAction.hpp>

#include <foundry/input/controls/GamepadLayout.hpp>
#include <foundry/settings/Settings.hpp>

#include <algorithm>

namespace foundry::input
{
    std::mutex ModAction::Mutex;
    std::vector<ModAction*> ModAction::Actions;

    ModAction::ModAction(Settings& store, std::string_view mod, std::string_view name, Binding defaults) :
        settings(store),
        section("input_" + std::string(mod)),
        id(name),
        original(std::move(defaults)),
        binding(original)
    {
        const auto saved = settings.Text(section, id + "_key", DesktopKeys::Name(original.Key));
        binding.Key = DesktopKeys::Code(saved);
        if (!saved.empty() && binding.Key == 0)
        {
            binding.Key = original.Key;
            Store(true);
        }
        binding.Button = static_cast<std::int32_t>(settings.Integer(section, id + "_button", original.Button, -1, GamepadLayout::Count - 1));
        std::scoped_lock lock(Mutex);
        Actions.push_back(this);
    }

    ModAction::~ModAction()
    {
        std::scoped_lock lock(Mutex);
        std::erase(Actions, this);
    }

    std::vector<ModAction::Binding> ModAction::GetBindings()
    {
        std::scoped_lock lock(Mutex);
        std::vector<Binding> result;
        result.reserve(Actions.size());
        for (const auto* action : Actions)
        {
            result.push_back(action->binding);
        }
        return result;
    }

    KeyCode ModAction::GetKey(std::size_t index)
    {
        std::scoped_lock lock(Mutex);
        return index < Actions.size() ? Actions[index]->binding.Key : 0;
    }

    std::int32_t ModAction::GetButton(std::size_t index)
    {
        std::scoped_lock lock(Mutex);
        return index < Actions.size() ? Actions[index]->binding.Button : -1;
    }

    void ModAction::Store(bool keyboard)
    {
        if (keyboard)
        {
            settings.SetText(section, id + "_key", DesktopKeys::Name(binding.Key));
            keyOwned = false;
        }
        else
        {
            settings.SetInteger(section, id + "_button", binding.Button);
            buttonOwned = false;
        }
        held.store(false, std::memory_order_relaxed);
    }

    void ModAction::SetKey(std::size_t index, KeyCode key)
    {
        std::scoped_lock lock(Mutex);
        if (index < Actions.size() && (key == 0 || !DesktopKeys::Name(key).empty()))
        {
            auto& action = *Actions[index];
            action.binding.Key = key;
            action.Store(true);
        }
    }

    void ModAction::SetButton(std::size_t index, std::int32_t button)
    {
        std::scoped_lock lock(Mutex);
        if (index < Actions.size() && button >= -1 && button < static_cast<std::int32_t>(GamepadLayout::Count))
        {
            auto& action = *Actions[index];
            action.binding.Button = button;
            action.Store(false);
        }
    }

    void ModAction::Reset(bool keyboard)
    {
        std::scoped_lock lock(Mutex);
        for (auto* action : Actions)
        {
            if (keyboard)
            {
                action->binding.Key = action->original.Key;
            }
            else
            {
                action->binding.Button = action->original.Button;
            }
            action->Store(keyboard);
        }
    }

    KeyMask ModAction::Filter(const DesktopKeys* keys, runner::ControllerPad& pad, bool playing) noexcept
    {
        KeyMask consumed;
        std::scoped_lock lock(Mutex);
        for (auto* action : Actions)
        {
            const bool active = playing && action->enabled.load(std::memory_order_relaxed);
            const KeyCode key = action->binding.Key;
            const auto button = action->binding.Button;
            const bool keyDown = keys && key != 0 && key < consumed.size() && !consumed[key] && keys->Held(key);
            action->keyOwned = keyDown && (action->keyOwned || active);
            if (action->keyOwned && playing)
            {
                consumed[key] = true;
            }

            bool down = false;
            if (button >= 0 && button < static_cast<std::int32_t>(GamepadLayout::Count))
            {
                down = button < 8 ? pad.Analog[button] >= 32 : (pad.Buttons & (1u << (button - 8))) != 0;
            }
            action->buttonOwned = down && (action->buttonOwned || active);
            if (action->buttonOwned && playing)
            {
                if (button < 8)
                {
                    pad.Analog[button] = 0;
                }
                else
                {
                    pad.Buttons &= static_cast<std::uint16_t>(~(1u << (button - 8)));
                }
            }
            action->held.store(active && (keyDown || down), std::memory_order_relaxed);
        }
        return consumed;
    }
}
