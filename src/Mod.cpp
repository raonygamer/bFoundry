#include "input/desktop/DesktopWindow.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"
#include "runtime/mods/manifest/Manifest.hpp"

namespace
{
    bool acceptsPackage(const char* directory, blackout::Runtime::Report report)
    {
        try
        {
            const auto path = std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(directory)));
            return mods::readManifest(path / "mod.json").IsRuntime;
        }
        catch (const std::exception& error)
        {
            if (report)
                report(error.what());
            return false;
        }
    }
}

BLACKOUT_EXPORT const blackout::Runtime* BlackoutQueryRuntime(std::uint32_t version)
{
    static constexpr blackout::Runtime s_Providers[]{
        { 2, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { 3, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { 4, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { 5, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { 6, sizeof(blackout::Runtime), mods::start, mods::shutdown, input::DesktopWindow::message },
        { blackout::RuntimeABIVersion, sizeof(blackout::Runtime), mods::start, mods::shutdown, input::DesktopWindow::message, acceptsPackage }
    };
    for (const auto& provider : s_Providers)
        if (provider.Version == version)
            return &provider;
    return nullptr;
}
