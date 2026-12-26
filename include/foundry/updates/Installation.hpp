#pragma once

#include <foundry/Export.hpp>

#include <foundry/updates/UpdateService.hpp>

#include <functional>

namespace foundry::updates
{
    class Workspace;

#ifdef __ANDROID__
    /// @return True if Android allows initiating an install. Otherwise shows the per-app permission screen.
    FOUNDRY_API bool PrepareAndroidInstallation();
#endif

    /// @param location Runner selected at launch.
    /// @return Writable installation parent, or app-private cache on Android.
    FOUNDRY_API std::filesystem::path GetUpdateDirectory(const Installation& location);

    /// Publishes a verified download using native installation semantics.
    /// @param area Staging workspace on the target filesystem.
    /// @param release Metadata for the verified ZIP or APK.
    /// @param stop Worker cancellation signal.
    /// @param commit Confirms the user has not withdrawn the request and locks out cancellation.
    /// @return Required action by the presentation thread.
    FOUNDRY_API Phase Apply(Workspace& area, const Release& release, std::stop_token stop, const std::function<void()>& commit);
}
