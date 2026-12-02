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

        bool activate() const
        {
            if (!Action)
                return false;
            Action();
            return true;
        }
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
            static const OptionsEntry s_Entry = root;
            return publishScreen(api, s_Entry.Title, s_Entry.Screen) &&
                   api.publishService((std::string(OptionsEntryPrefix) + s_Entry.Screen).c_str(), &s_Entry);
        }

        static bool publishScreen(const ModAPI& api, const char* title, const char* service)
        {
            static_assert(std::size(Rows) > 0);
            static const OptionScreen s_Screen{ title, nullptr, nullptr, std::size(Rows), [](std::size_t i) -> OptionRow
            {
                return { Rows[i].Label, "" };
            }, [](std::size_t i, OptionAction action)
            {
                const OptionLink link{ Rows[i].Label, Rows[i].Screen, Rows[i].Action };
                return action == OptionAction::Confirm && link.activate();
            } };
            static constexpr OptionLinks s_Links{ [](std::size_t i)
            {
                return Rows[i].Screen;
            } };
            return api.publishService(service, &s_Screen) && api.publishService(OptionLinks::serviceName(service).c_str(), &s_Links);
        }
    };
}
