#include "Internationalization.hpp"
#include "catalog/Captions.hpp"
#include "catalog/Catalog.hpp"
#include "catalog/LocalizationService.hpp"
#include "game/GameLanguage.hpp"
#include "game/RetailText.hpp"
#include "settings/Selection.hpp"

namespace
{
    localization::Catalog::Owner s_Owner{};
}

bool localization::Internationalization::start(const blackout::ModAPI& api)
{

    auto& catalog = localization::Catalog::instance();
    s_Owner = catalog.attach(api.ID, std::filesystem::u8path(api.Directory));
    if (!s_Owner)
        return false;

    static constexpr struct
    {
        const char* Namespace;
        const char* Asset;
    } s_Catalogs[]{
        { "blackout-i18n", "assets/translations/i18n.json" },
        { "blackout-audio", "assets/translations/audio.json" },
        { "blackout-display", "assets/translations/display.json" },
        { "blackout-input", "assets/translations/input.json" },
        { "blackout-interface", "assets/translations/interface.json" },
        { "blackout-cinematics", "assets/translations/cinematics.json" },
        { "blackout-truetype", "assets/translations/truetype.json" },
    };

    for (const auto& entry : s_Catalogs)
        if (!catalog.asset(s_Owner, entry.Asset, entry.Namespace))
            return false;
    return RetailText::instance().start(api) && localization::GameLanguage::publish(api, s_Owner) && localization::Selection::publish(api) && localization::Captions::publish(api) && localization::LocalizationService::publish(api);
}

void localization::Internationalization::event(const blackout::EventInfo& event)
{
    if ((event.Type == blackout::Event::Frame || event.Type == blackout::Event::Enabled))
        localization::Selection::notify();
}

void localization::Internationalization::stop()
{
    RetailText::instance().stop();
    Catalog::instance().detach(s_Owner);
    s_Owner = 0;
}
