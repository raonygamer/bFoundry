#include <foundry/updates/Installation.hpp>
#include <foundry/updates/Workspace.hpp>

#include <foundry/updates/DesktopPackage.hpp>

namespace foundry::updates
{
    Phase Apply(Workspace& area, const Release& release, std::stop_token stop, const std::function<void()>& commit)
    {
        const auto& directory = area.GetDirectory();
        const auto payload = directory / "payload";
        const DesktopPackage package(directory / release.File);
        package.Stage(payload, stop);
        commit();
        package.Publish(payload, directory.parent_path(), directory / "backup");
        area.Complete();
        return Phase::Restart;
    }
}
