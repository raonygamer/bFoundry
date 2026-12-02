#include "input/desktop/DesktopWindow.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"

BLACKOUT_EXPORT const blackout::Runtime* BlackoutQueryRuntime(std::uint32_t version)
{
    static constexpr blackout::Runtime s_Providers[]{
        { 2, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { 3, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { 4, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { 5, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { 6, sizeof(blackout::Runtime), mods::start, mods::shutdown, input::DesktopWindow::message },
        { blackout::RuntimeABIVersion, sizeof(blackout::Runtime), mods::start, mods::shutdown, input::DesktopWindow::message }
    };
    for (const auto& provider : s_Providers)
        if (provider.Version == version)
            return &provider;
    return nullptr;
}
