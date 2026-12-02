#pragma once
#include <blackout/I18N.hpp>
#include <blackout/ServiceRef.hpp>

namespace blackout
{
    struct LocalizationAssets
    {
        static bool publish(const ModAPI& api, const char* path)
        {
            ServiceRef<I18N> localization(api, I18NService);
            if (!localization)
                return false;
            auto owner = localization->connect(api);
            return owner && localization->registerAsset(owner, path);
        }
    };
}
