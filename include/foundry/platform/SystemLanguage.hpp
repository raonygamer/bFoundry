#pragma once

#include <foundry/Export.hpp>

#include <string>

namespace foundry::platform
{
    /// Reads the language used for system messages.
    ///
    /// @return Host language tag such as `fr-FR` or `pt_BR`, or an empty string if unavailable.
    FOUNDRY_API std::string GetSystemLanguage();
}
