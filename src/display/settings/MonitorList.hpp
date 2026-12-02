#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace display
{
    struct Resolution
    {
        std::uint32_t Width{}, Height{};
        auto operator<=>(const Resolution&) const = default;
    };

    struct Monitor
    {
        std::string Device;
        int Number;
        bool Primary;
        Resolution Desktop;
        std::vector<Resolution> Modes;
    };

    class MonitorList
    {
    public:
        void refresh();
        const Monitor* current(const std::string& device, int step = 0) const;

    private:
        std::vector<Monitor> m_Monitors;
    };
}
