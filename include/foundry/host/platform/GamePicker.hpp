#pragma once

#include <foundry/Export.hpp>

#include <filesystem>

namespace foundry::host::platform
{
    /// Resolve a missing default game using the last selection or the desktop chooser.
    /// @param game Default path, replaced with a validated image on selection.
    /// @return False when selection was cancelled or unavailable.
    FOUNDRY_API bool PickGame(std::filesystem::path& game);
}
