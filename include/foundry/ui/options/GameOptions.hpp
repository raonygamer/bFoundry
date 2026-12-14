#pragma once

#include <foundry/ui/options/OptionCatalog.hpp>

/// Game-owned profile settings under the native options menu.
namespace foundry::ui::options
{
    /// Resolves labels for consumers which display plain text outside a menu scene.
    ///
    /// @param label Game string name, localization key or English text.
    /// @return Caption in the current language on the title thread.
    FOUNDRY_API std::string OptionCaption(std::string_view label);

    /// Builds the Xbox profile's control layout editor.
    ///
    /// @return Title-only link to the original presets and custom mapping controls.
    FOUNDRY_API OptionRow ControllerSetup();

    /// Adds the original setup controls to the runtime's shared pages.
    ///
    /// @param catalog Runtime catalog being populated before mods start.
    /// @note The title and pause groups bind different functions to the same names. Resolve them on the title
    ///       thread against the current front end at the time of the press.
    FOUNDRY_API void AddGameOptions(OptionCatalog& catalog);
}
