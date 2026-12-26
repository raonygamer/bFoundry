#pragma once

#include <foundry/Export.hpp>

#include <filesystem>
#include <vector>

namespace foundry::host::platform
{
    /// Finds or creates the cache folder used for compiled shaders and other reusable data.
    ///
    /// @return Cache path in the user data folder, falling back to a sibling of the executable if that folder is
    ///         unavailable. Empty on directory creation failure.
    FOUNDRY_API std::filesystem::path GetCacheDirectory();

    /// Migrates the title hard disk and caches left by Blackout, the former name of bRunner.
    ///
    /// Existing bRunner directories take precedence. On Android there are no old directories.
    ///
    /// @return New paths of the folders successfully moved, for reporting to the user.
    FOUNDRY_API std::vector<std::filesystem::path> AdoptBlackoutData();

}
