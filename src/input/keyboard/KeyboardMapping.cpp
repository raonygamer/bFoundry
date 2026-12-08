#include <foundry/input/keyboard/KeyboardMapping.hpp>

#include <foundry/input/settings/KeyboardSettings.hpp>
#include <foundry/settings/Settings.hpp>

#include <algorithm>
#include <cctype>

namespace foundry::input
{
    namespace
    {
        constexpr std::string_view Section = "keys";
    }

    KeyboardMapping::KeyboardMapping(const DesktopKeys& keys, const KeyboardSettings& settings, Settings& file) :
        m_Keys(keys),
        m_Settings(settings),
        m_File(file)
    {
        auto layout = std::make_shared<Layout>();
        for (std::size_t i = 0; i < layout->size(); i++)
        {
            (*layout)[i] = parse(m_File.text(Section, KeyboardLayout::Actions[i].ID, KeyboardLayout::Actions[i].Defaults));
        }
        publish(std::move(layout));
    }

    KeyboardMapping::Keys KeyboardMapping::parse(std::string_view list)
    {
        Keys keys;
        while (!list.empty())
        {
            const std::size_t comma = list.find(',');
            if (const KeyCode key = DesktopKeys::code(list.substr(0, comma)))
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

    KeyboardMapping::Layout KeyboardMapping::defaults()
    {
        Layout layout;
        for (std::size_t i = 0; i < layout.size(); i++)
        {
            layout[i] = parse(KeyboardLayout::Actions[i].Defaults);
        }
        return layout;
    }

    std::string KeyboardMapping::join(const Keys& keys, bool labelled) const
    {
        std::string list;
        for (const KeyCode key : keys)
        {
            if (!list.empty())
            {
                list += ',';
            }
            list += labelled ? m_Keys.label(key) : std::string(DesktopKeys::name(key));
        }
        return list;
    }

    std::shared_ptr<const KeyboardMapping::Layout> KeyboardMapping::snapshot() const
    {
        std::scoped_lock lock(m_LayoutMutex);
        return m_Layout;
    }

    void KeyboardMapping::publish(std::shared_ptr<const Layout> layout)
    {
        std::scoped_lock lock(m_LayoutMutex);
        m_Layout = std::move(layout);
    }

    void KeyboardMapping::store(std::size_t action, Keys keys)
    {
        auto updated = std::make_shared<Layout>(*snapshot());
        m_File.setText(Section, KeyboardLayout::Actions[action].ID, join(keys, false));
        (*updated)[action] = std::move(keys);
        publish(std::move(updated));
        m_Revision.fetch_add(1, std::memory_order_relaxed);
    }

    void KeyboardMapping::change(std::size_t action, KeyCode key, std::int32_t slot)
    {
        if (action >= KeyboardLayout::ActionCount || slot < 0 || slot > 1)
        {
            return;
        }
        if (key != 0 && (DesktopKeys::name(key).empty() || (KeyboardLayout::Actions[action].Button == KeyboardLayout::RuntimeKey && DesktopKeys::mouse(key))))
        {
            return;
        }
        {
            std::scoped_lock lock(m_Edit);
            const Keys& current = (*snapshot())[action];
            std::array<KeyCode, 2> slots = {};
            std::copy_n(current.begin(), std::min(current.size(), slots.size()), slots.begin());
            if (key == slots[1 - slot])
            {
                slots[1 - slot] = 0;
            }
            slots[slot] = key;
            Keys keys;
            for (const KeyCode code : slots)
            {
                if (code != 0)
                {
                    keys.push_back(code);
                }
            }
            store(action, std::move(keys));
        }
        m_File.save();
    }

    void KeyboardMapping::clear(std::size_t action)
    {
        if (action >= KeyboardLayout::ActionCount)
        {
            return;
        }
        {
            std::scoped_lock lock(m_Edit);
            store(action, {});
        }
        m_File.save();
    }

    void KeyboardMapping::reset()
    {
        std::scoped_lock lock(m_Edit);
        for (const KeyboardAction& action : KeyboardLayout::Actions)
        {
            m_File.setText(Section, action.ID, action.Defaults);
        }
        publish(std::make_shared<Layout>(defaults()));
        m_Revision.fetch_add(1, std::memory_order_relaxed);
    }

    bool KeyboardMapping::bound(std::string_view id, KeyCode key) const
    {
        const auto layout = snapshot();
        for (std::size_t i = 0; i < layout->size(); i++)
        {
            if (KeyboardLayout::Actions[i].ID == id)
            {
                return std::ranges::find((*layout)[i], key) != (*layout)[i].end();
            }
        }
        return false;
    }

    std::string KeyboardMapping::labels(std::size_t action) const
    {
        const auto layout = snapshot();
        return action < layout->size() ? join((*layout)[action], true) : std::string();
    }

    std::string KeyboardMapping::buttonKey(std::int32_t button) const
    {
        const auto layout = snapshot();
        for (std::size_t i = 0; i < layout->size(); i++)
        {
            const Keys& keys = (*layout)[i];
            if (KeyboardLayout::Actions[i].Button != button || keys.empty())
            {
                continue;
            }
            std::string text = keys.front() == keys::Escape ? "Esc" : m_Keys.label(keys.front());
            std::ranges::transform(text, text.begin(), [](unsigned char c)
            {
                return static_cast<char>(std::toupper(c));
            });
            return text;
        }
        return {};
    }

    bool KeyboardMapping::anyHeld() const
    {
        const auto layout = snapshot();
        return std::ranges::any_of(*layout, [this](const Keys& keys)
        {
            return std::ranges::any_of(keys, [this](KeyCode key)
            {
                return m_Keys.held(key);
            });
        });
    }

    KeyboardSample KeyboardMapping::sample(bool playing, bool menu, bool typing) const
    {
        KeyboardSample result;
        const auto layout = snapshot();
        bool walk = false;
        std::array<std::int32_t, 8> directions = {};
        for (std::size_t i = 0; i < layout->size(); i++)
        {
            const std::int32_t button = KeyboardLayout::Actions[i].Button;
            const bool held = std::ranges::any_of((*layout)[i], [&](KeyCode key)
            {
                return !(menu && key == keys::Delete) && (playing || !DesktopKeys::wheel(key)) && m_Keys.held(key);
            });
            if (!held)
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
        const float scale = walk ? m_Settings.walkMultiplier() : 1.f;
        result.Pad.LeftX = static_cast<std::int16_t>((directions[3] - directions[2]) * scale * Full);
        result.Pad.LeftY = static_cast<std::int16_t>((directions[0] - directions[1]) * scale * Full);
        result.Pad.RightX = static_cast<std::int16_t>((directions[7] - directions[6]) * Full);
        result.Pad.RightY = static_cast<std::int16_t>((directions[4] - directions[5]) * Full);
        return result;
    }
}
