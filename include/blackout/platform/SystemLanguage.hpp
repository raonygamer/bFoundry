#pragma once

#include <blackout/Export.hpp>

#include <string>

namespace blackout::platform
{
    // The language the user's system shows its own text in, as a language tag such as
    // "fr-FR" or "pt_BR", as the system gives it; empty where it gives none.
    BLACKOUT_API std::string systemLanguage();
}
