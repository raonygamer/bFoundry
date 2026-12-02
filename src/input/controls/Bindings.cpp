#include "Bindings.hpp"
#include <array>
#include <blackout/ServiceRef.hpp>

namespace input
{
    namespace
    {
        constexpr char s_Key[] = "controller_layout";
    }

    Bindings Bindings::s_Instance;

    blackout::GamepadLayout Bindings::layout()
    {
        std::lock_guard lock(s_Instance.m_Mutex);
        return s_Instance.m_Layout;
    }

    blackout::ButtonPrompt Bindings::prompt(int action)
    {
        return s_Instance.m_Hardware->prompt(layout().physical(action));
    }

    void Bindings::remap(const blackout::GamepadLayout& layout, std::uint8_t* analog, std::uint16_t& buttons)
    {
        if (layout.original())
            return;
        std::array<std::uint8_t, 8> outputs;
        std::uint16_t digital{};
        for (int i = 0; i < 16; ++i)
        {
            const int source = layout.physical(i);
            const auto pressure = source < 8 ? analog[source] : std::uint8_t(((buttons >> (source - 8)) & 1) * 255);
            if (i < 8)
                outputs[i] = pressure;
            else if (pressure >= 32)
                digital |= std::uint16_t(1u << (i - 8));
        }
        std::ranges::copy(outputs, analog);
        buttons = digital;
    }

    void Bindings::capture(blackout::GamepadCapture& state, int action)
    {
        auto& self = s_Instance;
        if (static_cast<unsigned>(action) >= blackout::GamepadLayout::Buttons.size())
            state.Done = true;
        if (state.Done)
            return;
        const int button = self.m_Hardware->pressed();
        if (self.m_Hardware->captureCancelled())
            state.Finishing = true;
        if (button < 0)
        {
            state.Armed = true;
            state.Done = state.Finishing;
            return;
        }
        if (!state.Armed || state.Finishing)
            return;
        state.Finishing = true;
        {
            std::lock_guard lock(self.m_Mutex);
            int other = self.m_Layout.action(button);
            if (other == action || other < 0)
                return;
            std::swap(self.m_Layout.Keys[action], self.m_Layout.Keys[other]);
            self.m_Strings->write(s_Key, self.m_Layout.Keys);
        }
        self.m_File->save();
    }

    void Bindings::reset()
    {
        std::lock_guard lock(s_Instance.m_Mutex);
        s_Instance.m_Layout = {};
        s_Instance.m_Strings->write(s_Key, s_Instance.m_Layout.Keys);
    }

    bool Bindings::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::PreferenceStrings> strings(api, blackout::PreferenceStringsService);
        blackout::ServiceRef<blackout::GamepadHardware> hardware(api, blackout::GamepadHardwareService);
        blackout::ServiceRef<blackout::PreferenceFile> file(api, blackout::PreferenceFileService);
        if (!strings || !hardware || !file)
            return false;
        auto& self = s_Instance;
        self.m_Hardware = &*hardware;
        self.m_Strings = &*strings;
        self.m_File = &*file;
        blackout::GamepadLayout saved;
        if (strings->read(s_Key, saved.Keys) && std::ranges::is_permutation(std::string_view(saved.Keys), blackout::GamepadLayout::Buttons))
            self.m_Layout = saved;
        else
            reset();
        static constexpr blackout::GamepadBindings s_Mapping{ layout, remap, capture, reset };
        return api.publishService(blackout::GamepadBindingsService, &s_Mapping);
    }
}
