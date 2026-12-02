#pragma once
#include <blackout/OptionsEntry.hpp>

namespace blackout
{
    struct OptionCategories
    {
        using Visitor = void (*)(void*, const OptionsEntry&);
        void (*Visit)(void*, Visitor);

        void visit(void* context, Visitor visitor) const
        {
            Visit(context, visitor);
        }
    };

    inline std::string optionsPageCategories(const char* page)
    {
        return std::string("blackout-ui.options.categories.1.") + page;
    }

    inline constexpr char OptionCategoriesService[] = "blackout-ui.options.categories.1";
}
