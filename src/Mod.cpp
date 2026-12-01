#include "catalog/Captions.hpp"
#include "catalog/Catalog.hpp"
#include "catalog/LocalizationService.hpp"
#include "game/GameLanguage.hpp"
#include "settings/Selection.hpp"
BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char* directory)
{
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api) || !directory)
        return false;
    auto& catalog = localization::Catalog::instance();
    auto owner = catalog.attach(api->ID, std::filesystem::u8path(directory));
    return owner && catalog.asset(owner, "assets/translations/interface.json") &&
           localization::GameLanguage::publish(*api, owner) && localization::Selection::publish(*api) && localization::Captions::publish(*api) && localization::LocalizationService::publish(*api);
}
BLACKOUT_EXPORT void BlackoutEvent(const blackout::EventInfo* event)
{
    if (event && (event->Type == blackout::Event::Frame || event->Type == blackout::Event::Enabled))
        localization::Selection::notify();
}
