#pragma once

#include <foundry/Identifier.hpp>

namespace foundry
{
    /// Manifest identity of a single loaded mod instance. Borrow the loader's
    /// original instance through Stop when registering services on its behalf.
    struct ModIdentity
    {
        std::string_view ID;        ///< Package name used for dependencies and storage.
        std::string_view UUID;      ///< Stable package identity across releases.
        std::string_view Namespace; ///< Prefix for identifiers owned by this package.

        /// @param name Unqualified local name.
        /// @return Identifier in this mod's namespace, or zero for an invalid name.
        constexpr Identifier Identify(std::string_view name) const noexcept
        {
            return Identifier(Namespace, name);
        }
    };
}
