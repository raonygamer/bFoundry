#pragma once
#include <blackout/I18N.hpp>
namespace i18n
{
    class LocalizationService
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        static blackout::LocalizationOwner connect(const blackout::ModAPI* api);
    };
}
