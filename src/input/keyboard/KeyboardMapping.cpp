#include <foundry/input/keyboard/KeyboardMapping.hpp>

#include <foundry/input/controls/BindingResolver.hpp>
#include <foundry/input/settings/KeyboardSettings.hpp>
#include <foundry/settings/Settings.hpp>

#include <algorithm>
#include <cctype>

namespace foundry::input
{
    namespace
    {
        constexpr std::string_view Section = "keys"; ///< Settings object containing comma-separated binding lists.
    }

    KeyboardMapping::KeyboardMapping(const DesktopKeys& desktopKeys, const KeyboardSettings& keyboardSettings, Settings& settingsFile) :
        keys(desktopKeys),
        settings(keyboardSettings),
        file(settingsFile)
    {
        auto parsed = std::make_shared<Layout>();
        for (std::size_t i = 0; i < parsed->size(); i++)
        {
            (*parsed)[i] = Parse(file.Text(Section, KeyboardLayout::Actions[i].ID, KeyboardLayout::Actions[i].Defaults));
        }
        Publish(std::move(parsed));
    }

    KeyboardMapping::Keys KeyboardMapping::Parse(std::string_view list)
    {
        Keys keys;
        while (!list.empty())
        {
            const std::size_t comma = list.find(',');
            if (const auto key = KeyChord::Parse(list.substr(0, comma)); key.Size())
            {
                keys.push_back(key);
            }
            if (comma == std::string_view::npos)
            {
                break;
            }
            list.remove_prefix(comma + 1);
        }
        return keys;
    }

    KeyboardMapping::Layout KeyboardMapping::GetDefaults()
    {
        Layout layout;
        for (std::size_t i = 0; i < layout.size(); i++)
        {
            layout[i] = Parse(KeyboardLayout::Actions[i].Defaults);
        }
        return layout;
    }

    std::string KeyboardMapping::Join(const Keys& actionKeys, bool labelled) const
    {
        std::string list;
        for (const auto& key : actionKeys)
        {
            if (!list.empty())
            {
                list += ',';
            }
            list += key.Text(labelled ? &keys : nullptr);
        }
        return list;
    }

    std::shared_ptr<const KeyboardMapping::Layout> KeyboardMapping::GetSnapshot() const
    {
        std::scoped_lock lock(layoutMutex);
        return layout;
    }

    void KeyboardMapping::Publish(std::shared_ptr<const Layout> replacement)
    {
        std::scoped_lock lock(layoutMutex);
        layout = std::move(replacement);
    }

    void KeyboardMapping::Store(std::size_t action, Keys actionKeys)
    {
        auto updated = std::make_shared<Layout>(*GetSnapshot());
        file.SetText(Section, KeyboardLayout::Actions[action].ID, Join(actionKeys, false));
        (*updated)[action] = std::move(actionKeys);
        Publish(std::move(updated));
        revision.fetch_add(1, std::memory_order_relaxed);
    }

    void KeyboardMapping::Change(std::size_t action, KeyCode key, std::int32_t slot)
    {
        ChangeChord(action, { { key } }, slot);
    }

    KeyChord KeyboardMapping::GetChord(std::size_t action, std::size_t slot) const
    {
        const auto current = GetSnapshot();
        if (action >= current->size() || slot >= (*current)[action].size())
            return {};
        return (*current)[action][slot];
    }

    bool KeyboardMapping::ChangeChord(std::size_t action, KeyChord chord, std::int32_t slot)
    {
        if (action >= KeyboardLayout::ActionCount || slot < 0 || slot > 1)
            return false;
        if (chord.Parts != KeyChord().Parts && chord.Mask().none())
            return false;
        for (auto code : chord.Parts)
            if (code && DesktopKeys::Name(code).empty())
                return false;
        if (KeyboardLayout::Actions[action].Button == KeyboardLayout::RuntimeKey && chord.HasMouse())
            return false;
        {
            std::scoped_lock lock(edit);
            const auto snapshot = GetSnapshot();
            const auto& current = (*snapshot)[action];
            std::array<KeyChord, 2> slots = {};
            std::copy_n(current.begin(), std::min(current.size(), slots.size()), slots.begin());
            if (chord.Mask() == slots[1 - slot].Mask())
                slots[1 - slot] = {};
            slots[slot] = chord;
            Keys actionKeys;
            for (const auto& entry : slots)
                if (entry.Size())
                    actionKeys.push_back(entry);
            Store(action, std::move(actionKeys));
        }
        file.Save();
        return true;
    }

    void KeyboardMapping::Clear(std::size_t action)
    {
        if (action >= KeyboardLayout::ActionCount)
        {
            return;
        }
        {
            std::scoped_lock lock(edit);
            Store(action, {});
        }
        file.Save();
    }

    void KeyboardMapping::Reset()
    {
        std::scoped_lock lock(edit);
        for (const KeyboardAction& action : KeyboardLayout::Actions)
        {
            file.SetText(Section, action.ID, action.Defaults);
        }
        Publish(std::make_shared<Layout>(GetDefaults()));
        revision.fetch_add(1, std::memory_order_relaxed);
    }

    bool KeyboardMapping::IsBound(std::string_view id, KeyCode key) const
    {
        const auto current = GetSnapshot();
        for (std::size_t i = 0; i < current->size(); i++)
        {
            if (KeyboardLayout::Actions[i].ID == id)
            {
                return std::ranges::any_of((*current)[i], [key](const KeyChord& chord)
                {
                    return key && std::ranges::find(chord.Parts, key) != chord.Parts.end();
                });
            }
        }
        return false;
    }

    std::string KeyboardMapping::Labels(std::size_t action) const
    {
        const auto current = GetSnapshot();
        return action < current->size() ? Join((*current)[action], true) : std::string();
    }

    std::string KeyboardMapping::ButtonKey(std::int32_t button) const
    {
        const auto current = GetSnapshot();
        for (std::size_t i = 0; i < current->size(); i++)
        {
            const Keys& actionKeys = (*current)[i];
            if (KeyboardLayout::Actions[i].Button != button || actionKeys.empty())
            {
                continue;
            }
            std::string text = actionKeys.front().Text(&keys);
            std::ranges::transform(text, text.begin(), [](unsigned char c)
            {
                return static_cast<char>(std::toupper(c));
            });
            return text;
        }
        return {};
    }

    bool KeyboardMapping::IsAnyHeld() const
    {
        const auto current = GetSnapshot();
        return std::ranges::any_of(*current, [this](const Keys& actionKeys)
        {
            return std::ranges::any_of(actionKeys, [this](const KeyChord& chord)
            {
                return std::ranges::any_of(chord.Parts, [this](KeyCode key)
                {
                    return key && keys.Held(key);
                });
            });
        });
    }

    KeyboardSample KeyboardMapping::Sample(bool playing, bool menu, bool typing) const
    {
        return Sample(playing, menu, typing, {});
    }

    KeyboardSample KeyboardMapping::Sample(bool playing, bool menu, bool typing, const KeyMask& consumed) const
    {
        return Report(BindingResolver::Keyboard(*this, playing, menu, consumed), playing, typing);
    }

    KeyboardSample KeyboardMapping::Report(std::uint32_t actions, bool playing, bool typing) const
    {
        KeyboardSample result;
        bool walk = false;
        std::array<std::int32_t, 8> directions = {};
        for (std::size_t i = 0; i < KeyboardLayout::ActionCount; ++i)
        {
            const std::int32_t button = KeyboardLayout::Actions[i].Button;
            if (!(actions & (1u << i)))
            {
                continue;
            }
            // The runtime's own key, which presses nothing of the controller's.
            if (button == KeyboardLayout::RuntimeKey)
            {
                result.HideHUD = !typing;
                continue;
            }
            result.Used = true;
            if (button == KeyboardLayout::Pause)
            {
                result.Pause = true;
            }
            else if (!typing)
            {
                if (button == KeyboardLayout::Walk)
                {
                    walk = true;
                }
                else if (button >= KeyboardLayout::Move)
                {
                    // The view's keys turn it only in play.
                    directions[button - KeyboardLayout::Move] = button < KeyboardLayout::Look || playing ? 1 : 0;
                }
                else if (button < 8)
                {
                    result.Pad.Analog[button] = 255;
                }
                else
                {
                    result.Pad.Buttons |= static_cast<std::uint16_t>(1u << (button - 8));
                }
            }
        }
        constexpr float Full = 32767.f;
        const float scale = walk ? settings.GetWalkMultiplier() : 1.f;
        result.Pad.LeftX = static_cast<std::int16_t>((directions[3] - directions[2]) * scale * Full);
        result.Pad.LeftY = static_cast<std::int16_t>((directions[0] - directions[1]) * scale * Full);
        result.Pad.RightX = static_cast<std::int16_t>((directions[7] - directions[6]) * Full);
        result.Pad.RightY = static_cast<std::int16_t>((directions[4] - directions[5]) * Full);
        return result;
    }
}
