#include "KeyboardMapping.hpp"
#include "../settings/KeyboardSettings.hpp"
#include "KeyboardPad.hpp"
#include <algorithm>
#include <blackout/ServiceRef.hpp>
#include <cctype>

namespace input
{
    namespace
    {
        constexpr char s_Table[] = "keys";

        const char* borrow(std::string value)
        {
            thread_local std::string s_Text;
            s_Text = std::move(value);
            return s_Text.c_str();
        }
    }

    KeyboardMapping KeyboardMapping::s_Instance;

    KeyboardMapping::Keys KeyboardMapping::parse(std::string_view list) const
    {
        Keys keys;
        while (!list.empty())
        {
            auto comma = list.find(',');
            if (int key = m_Hardware->code(std::string(list.substr(0, comma)).c_str()))
                keys.push_back(key);
            if (comma == list.npos)
                break;
            list.remove_prefix(comma + 1);
        }
        return keys;
    }

    KeyboardMapping::Layout KeyboardMapping::defaults() const
    {
        Layout result;
        for (std::size_t i = 0; i < result.size(); ++i) result[i] = parse(KeyboardLayout::Actions[i].Defaults);
        return result;
    }

    std::string KeyboardMapping::join(const Keys& keys, bool labels) const
    {
        std::string result;
        for (int key : keys)
        {
            if (!result.empty())
                result += ',';
            result += labels ? m_Hardware->label(key) : m_Hardware->name(key);
        }
        return result;
    }

    void KeyboardMapping::change(std::size_t action, int key, int slot)
    {
        if (action >= std::size(KeyboardLayout::Actions) || slot < -1 || slot > 1 ||
            (key && (!m_Hardware->name(key) || (KeyboardLayout::Actions[action].Button == KeyboardLayout::HostKey && m_Hardware->mouse(key)))))
            return;
        {
            std::lock_guard lock(m_Edit);
            auto updated = std::make_shared<Layout>(*m_Layout.load());
            auto& keys = (*updated)[action];
            std::array<int, 2> slots{};
            if (slot >= 0)
            {
                std::copy_n(keys.begin(), std::min(keys.size(), slots.size()), slots.begin());
                if (key == slots[1 - slot])
                    slots[1 - slot] = 0;
                slots[slot] = key;
            }
            keys.clear();
            for (int code : slots)
                if (code)
                    keys.push_back(code);
            m_Preferences->set(s_Table, KeyboardLayout::Actions[action].ID, join(keys, false).c_str());
            m_Layout.store(std::move(updated));
            ++m_Revision;
        }
        m_File->save();
    }

    std::uint64_t KeyboardMapping::revision()
    {
        return s_Instance.m_Revision.load();
    }

    void KeyboardMapping::reset()
    {
        auto& self = s_Instance;
        std::lock_guard lock(self.m_Edit);
        for (const auto& action : KeyboardLayout::Actions) self.m_Preferences->set(s_Table, action.ID, nullptr);
        self.m_Layout.store(std::make_shared<Layout>(self.defaults()));
        ++self.m_Revision;
    }

    std::string KeyboardMapping::buttonKey(int button) const
    {
        const auto layout = m_Layout.load();
        for (std::size_t i = 0; i < layout->size(); ++i)
        {
            const auto& keys = (*layout)[i];
            if (KeyboardLayout::Actions[i].Button != button || keys.empty())
                continue;
            std::string text = keys.front() == 0x1b ? "Esc" : m_Hardware->label(keys.front());
            std::ranges::transform(text, text.begin(), [](unsigned char c)
            {
                return char(std::toupper(c));
            });
            return text;
        }
        return {};
    }

    bool KeyboardMapping::anyHeld() const
    {
        auto layout = m_Layout.load();
        for (const auto& keys : *layout)
            if (std::ranges::any_of(keys, [this](int key)
            {
                return m_Hardware->held(key);
            }))
                return true;
        return false;
    }

    blackout::KeyboardSample KeyboardMapping::sample(bool playing, bool menu, bool typing) const
    {
        blackout::KeyboardSample result{};
        auto layout = m_Layout.load();
        bool walk = false;
        int directions[8]{};
        for (std::size_t i = 0; i < layout->size(); ++i)
        {
            const auto button = KeyboardLayout::Actions[i].Button;
            if (button == KeyboardLayout::HostKey)
                continue;
            if (!std::ranges::any_of((*layout)[i], [&](int key)
            {
                return !(menu && key == 0x2e) && (playing || !m_Hardware->wheel(key)) && m_Hardware->held(key);
            }))
                continue;
            result.Used = true;
            if (button == 12)
                result.Pause = true;
            else if (!typing)
            {
                if (button == KeyboardLayout::Walk)
                    walk = true;
                else if (button >= 16)
                    directions[button - 16] = (button < 20 || playing);
                else if (button < 8)
                    result.Analog[button] = 255;
                else
                    result.Buttons |= std::uint16_t(1u << (button - 8));
            }
        }
        constexpr int full = 32767;
        const float scale = walk ? KeyboardSettings::walkMultiplier() : 1.f;
        result.LX = std::int16_t((directions[3] - directions[2]) * scale * full);
        result.LY = std::int16_t((directions[0] - directions[1]) * scale * full);
        result.RX = std::int16_t((directions[7] - directions[6]) * full);
        result.RY = std::int16_t((directions[4] - directions[5]) * full);
        return result;
    }

    bool KeyboardMapping::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::KeyboardHardware> hardware(api, blackout::KeyboardHardwareService);
        blackout::ServiceRef<blackout::PreferenceStringTable> preferences(api, blackout::PreferenceStringTableService);
        blackout::ServiceRef<blackout::PreferenceFile> file(api, blackout::PreferenceFileService);
        if (!hardware || !preferences || !file)
            return false;
        auto& self = s_Instance;
        self.m_Hardware = &*hardware;
        self.m_Preferences = &*preferences;
        self.m_File = &*file;
        auto layout = std::make_shared<Layout>(self.defaults());
        preferences->visit(s_Table, layout.get(), [](void* context, const char* id, const char* value)
        {
            auto& layout = *static_cast<Layout*>(context);
            for (std::size_t i = 0; i < layout.size(); ++i)
                if (std::string_view(id) == KeyboardLayout::Actions[i].ID)
                {
                    layout[i] = s_Instance.parse(value);
                    break;
                }
        });
        self.m_Layout.store(std::move(layout));
        return api.publishService(blackout::KeyboardBindingsService, &operations()) && KeyboardPad::publish(api, *hardware, operations());
    }

    const blackout::KeyboardBindings& KeyboardMapping::operations()
    {
        static constexpr blackout::KeyboardBindings s_Operations{
            []
        {
            return s_Instance.anyHeld();
        },
            [](bool playing, bool menu, bool typing)
        {
            return s_Instance.sample(playing, menu, typing);
        },
            [](const char* id, int key)
        {
            auto layout = s_Instance.m_Layout.load();
            for (std::size_t i = 0; id && i < layout->size(); ++i)
                if (std::string_view(id) == KeyboardLayout::Actions[i].ID)
                    return std::ranges::find((*layout)[i], key) != (*layout)[i].end();
            return false;
        },
            [](std::size_t index)
        {
            auto layout = s_Instance.m_Layout.load();
            return borrow(index < layout->size() ? s_Instance.join((*layout)[index], true) : std::string{});
        },
            [](int button)
        {
            return borrow(s_Instance.buttonKey(button));
        },
            [](std::size_t action, int key, int slot)
        {
            if (slot >= 0)
                s_Instance.change(action, key, slot);
        },
            [](std::size_t action)
        {
            s_Instance.change(action, 0, -1);
        },
            []
        {
            reset();
            s_Instance.m_File->save();
        }
        };
        return s_Operations;
    }
}
