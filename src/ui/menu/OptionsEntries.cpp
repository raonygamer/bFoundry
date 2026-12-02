#include "OptionsEntries.hpp"
#include <algorithm>
#include <blackout/FullscreenPage.hpp>
#include <blackout/OptionCategories.hpp>
#include <blackout/OptionScreen.hpp>
#include <blackout/OptionsEntry.hpp>
#include <blackout/ServiceDirectory.hpp>
#include <blackout/ServiceRef.hpp>
#include <tuple>

namespace ui
{
    std::vector<OptionsLink> OptionsEntries::available(const blackout::ModAPI& api, const char* page)
    {
        std::vector<OptionsLink> result;
        auto append = [](void* context, const blackout::OptionsEntry& entry)
        {
            if (entry.Title && entry.Screen)
                static_cast<std::vector<OptionsLink>*>(context)->push_back({ entry.Title, entry.Screen, entry.Order });
        };
        blackout::ServiceRef<blackout::ServiceDirectory> directory(api, blackout::ServiceDirectoryService);
        if (!directory)
            return result;
        std::vector<std::string> names;
        const auto scoped = blackout::optionsPagePrefix(page);
        for (const auto* prefix : { blackout::OptionsEntryPrefix, scoped.c_str() })
            directory->visit(prefix, &names, [](void* destination, const char* name)
            {
                static_cast<std::vector<std::string>*>(destination)->emplace_back(name);
            });
        for (const auto& name : names)
        {
            blackout::ServiceRef<blackout::OptionsEntry> entry(api, name.c_str());
            if (entry && entry->Screen && (blackout::ServiceRef<blackout::OptionScreen>(api, entry->Screen) || blackout::ServiceRef<blackout::FullscreenPage>(api, blackout::FullscreenPage::serviceName(entry->Screen).c_str())))
                append(&result, *entry);
        }
        const auto category = blackout::optionsPageCategories(page);
        for (const auto* name : { blackout::OptionCategoriesService, category.c_str() })
            if (blackout::ServiceRef<blackout::OptionCategories> categories(api, name); categories)
                categories->visit(&result, append);
        std::ranges::sort(result, [](const auto& a, const auto& b)
        {
            return std::tie(a.Order, a.Screen) < std::tie(b.Order, b.Screen);
        });
        return result;
    }
}
