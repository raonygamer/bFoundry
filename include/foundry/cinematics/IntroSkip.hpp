#pragma once

#include <foundry/Export.hpp>

/// Shared title updates used by fixes and feature hooks.
namespace foundry::fixes
{
    class FilmUpdate;
}

namespace foundry::cinematics
{
    /// Installs the optional startup skip while leaving menu backgrounds playing.
    ///
    /// @param films Film update dispatcher that retains the callback.
    /// @return False if the dispatcher cannot register the update.
    /// @note The film player identifies the publisher logos and introduction by their LO_ and 02_ prefixes.
    ///       Setting its skip flag ends them as a button press would.
    FOUNDRY_API bool SkipIntros(fixes::FilmUpdate& films);

    /// Changes the startup skip policy for subsequent film updates.
    ///
    /// @param skipping Whether to request a skip as soon as an intro plays.
    /// @note Safe to change while the title runs.
    FOUNDRY_API void SetSkipIntros(bool skipping) noexcept;
    /// Reads the skip preference independently of hook installation.
    ///
    /// @return True when startup films should be skipped.
    FOUNDRY_API bool SkipsIntros() noexcept;
}
