#pragma once

#include <foundry/Export.hpp>

#include <foundry/GAddress.hpp>

#include <span>
#include <string_view>

namespace foundry::game
{
    class CodeSearch;

    /// An instruction a fix hooks, at its address in the USA release, and the code that shows it is there, in
    /// libhat's notation, with the addresses in it left out: they differ between the releases.
    struct CodeSite
    {
        foundry::GAddress Address; ///< USA instruction address translated for the running release on use.
        std::string_view Code;     ///< Borrowed signature with wildcards for release-dependent operands.
    };

    /// Verifies all instruction sites before a fix installs any hooks.
    ///
    /// @param code Search bound to the running executable.
    /// @param fix Feature name for the first mismatch diagnostic.
    /// @param sites Required instructions in checking order.
    /// @return True if every site matches, including an empty set. A mismatch logs the site and disables the fix.
    FOUNDRY_API bool Present(const CodeSearch& code, std::string_view fix, std::span<const CodeSite> sites);
}
