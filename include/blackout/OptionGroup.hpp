#pragma once
#include <blackout/OptionScreen.hpp>
#include <blackout/OptionsEntry.hpp>
#include <iterator>
#include <string>

namespace blackout
{
    struct OptionLink
    {
        const char *Label, *Screen;
        void (*Action)(){};
    };
    struct OptionLinks
    {
        const char* (*Target)(std::size_t index);
        const char* target(std::size_t index) const
        {
            return Target(index);
        }
        static std::string serviceName(const char* screen)
        {
            return std::string(screen) + ".links";
        }
    };
    // A row links to a child screen or runs a local action. The scene owns Back and focus history.
    template <const auto& Rows>
    class OptionGroup
    {
    public:
        static bool publish(const ModAPI& api, const OptionsEntry& root)
        {
            static const OptionsEntry entry = root;
            return publishScreen(api, entry.Title, entry.Screen) &&
                   api.publishService((std::string(OptionsEntryPrefix) + entry.Screen).c_str(), &entry);
        }

        static bool publishScreen(const ModAPI& api, const char* title, const char* service)
        {
            static_assert(std::size(Rows) > 0);
            static const OptionScreen screen{ title, nullptr, nullptr, std::size(Rows), [](std::size_t i) -> OptionRow
            {
                return { Rows[i].Label, "" };
            }, [](std::size_t i, OptionAction action)
            {
                if (action != OptionAction::Confirm || !Rows[i].Action)
                    return false;
                Rows[i].Action();
                return true;
            } };
            static constexpr OptionLinks links{ [](std::size_t i)
            {
                return Rows[i].Screen;
            } };
            return api.publishService(service, &screen) && api.publishService(OptionLinks::serviceName(service).c_str(), &links);
        }
    };
}
