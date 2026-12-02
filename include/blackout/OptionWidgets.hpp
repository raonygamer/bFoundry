#pragma once
#include <blackout/ModAPI.hpp>
#include <string>

namespace blackout
{
    // Optional input and artwork for native option rows. Poll consumes the current
    // tick while a control is listening, including the release that finishes capture.
    struct OptionWidgets
    {
        void (*Begin)();
        bool (*Poll)();
        const char* (*Icon)(std::size_t row);

        static std::string serviceName(const char* screen)
        {
            return std::string(screen) + ".widgets";
        }

        bool publish(const ModAPI& api, const char* screen) const
        {
            return api.publishService(serviceName(screen).c_str(), this);
        }

        void begin() const
        {
            if (Begin)
                Begin();
        }

        bool poll() const
        {
            return Poll && Poll();
        }

        bool hasIcons() const
        {
            return Icon != nullptr;
        }

        const char* icon(std::size_t row) const
        {
            return Icon ? Icon(row) : nullptr;
        }
    };
}
