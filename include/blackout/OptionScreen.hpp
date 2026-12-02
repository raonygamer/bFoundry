#pragma once
#include <blackout/MenuPage.hpp>

namespace blackout
{
    enum class OptionAction
    {
        Previous,
        Next,
        Confirm
    };

    struct OptionRow
    {
        const char *Label, *Value;
    };

    // The feature supplies live rows and actions. The UI module owns the Flash scene.
    struct OptionScreen
    {
        const char *Title, *BackPage, *BackButton;
        std::size_t Count;
        OptionRow (*Row)(std::size_t index);
        bool (*Activate)(std::size_t index, OptionAction action);

        OptionRow row(std::size_t index) const
        {
            return Row(index);
        }

        bool activate(std::size_t index, OptionAction action) const
        {
            return Activate(index, action);
        }
    };

    struct NativeOptionsV1
    {
        bool (*Open)(const char* screenService);

        bool open(const char* screenService) const
        {
            return Open(screenService);
        }
    };

    inline constexpr char NativeOptionsServiceV1[] = "blackout-ui.options.1";

    struct NativeOptions
    {
        bool (*Open)(const char* screenService, std::size_t initialFocus);

        bool open(const char* screenService, std::size_t initialFocus = 0) const
        {
            return Open(screenService, initialFocus);
        }
    };

    inline constexpr char NativeOptionsService[] = "blackout-ui.options.2";
}
