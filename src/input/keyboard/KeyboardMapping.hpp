#pragma once
#include "KeyboardLayout.hpp"
#include <array>
#include <atomic>
#include <blackout/KeyboardBindings.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/PreferenceStringTable.hpp>
#include <blackout/Preferences.hpp>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace input
{
    class KeyboardMapping
    {
    public:
        static const blackout::KeyboardBindings& operations();
        static void reset();
        static std::uint64_t revision();
        static bool publish(const blackout::ModAPI& api);

    private:
        using Keys = std::vector<int>;
        using Layout = std::array<Keys, std::size(KeyboardLayout::Actions)>;
        static KeyboardMapping s_Instance;
        const blackout::KeyboardHardware* m_Hardware{};
        const blackout::PreferenceStringTable* m_Preferences{};
        const blackout::PreferenceFile* m_File{};
        std::atomic<std::shared_ptr<const Layout>> m_Layout;
        std::mutex m_Edit;
        std::atomic<std::uint64_t> m_Revision{};
        Layout defaults() const;
        Keys parse(std::string_view saved) const;
        std::string join(const Keys& keys, bool labels) const;
        void change(std::size_t action, int key, int slot);
        bool anyHeld() const;
        blackout::KeyboardSample sample(bool playing, bool menu, bool typing) const;
        std::string buttonKey(int button) const;
    };
}
