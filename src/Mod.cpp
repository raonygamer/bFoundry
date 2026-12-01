#include "browser/Browser.hpp"
#include "mods/lifecycle/ModManager.hpp"
#include "mods/menu/ModManagement.hpp"
BLACKOUT_EXPORT const blackout::Runtime* BlackoutQueryRuntime(std::uint32_t version)
{
    static constexpr blackout::Runtime runtime{ blackout::RuntimeABIVersion, sizeof(blackout::Runtime), mods::Start, mods::Tick, mods::Shutdown };
    return version == runtime.Version ? &runtime : nullptr;
}
BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*)
{
    return api && api->Version == blackout::APIVersion && api->Size >= sizeof(*api) &&
           api->publishService(blackout::ModImportService, &mods::ModManagement::imports()) &&
           api->publishService("menu.mods.2", &mods::ModManagement::service()) &&
           api->publishService(blackout::ModsMenuService, &mods::ModManagement::service()) && runtime::Browser::publish(*api);
}
