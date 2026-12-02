#pragma once
#include <cstddef>
#include <string>

namespace blackout
{
    // Adopt the existing button, its label and its value clip from a retail Options movie.
    // The original script continues to own input, animation, localization and persistence.
    struct RetailOptionRow
    {
        const char *Button, *Label, *Value;
    };

    struct RetailOptionRows
    {
        const RetailOptionRow* Rows;
        std::size_t Count;

        static std::string serviceName(const char* page, const char* screen)
        {
            return std::string("blackout-ui.retail-rows.") + page + "." + screen;
        }
    };
}
