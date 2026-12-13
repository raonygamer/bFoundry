#pragma once

#include <foundry/Export.hpp>
#include <foundry/SymbolKind.hpp>

#include <foundry/game/CodeSite.hpp>

#include <bjit/guest/Memory.hpp>

#include <string_view>

namespace foundry::game
{
    class CodeSearch;
}

namespace foundry::detail
{
    /// Shared identity of a GFunction or GPointer inventoried in namespace black.
    ///
    /// The runtime and mods use the same noncopyable, immovable descriptor. Startup maps its USA location to the
    /// running release and leaves the address null if any expected code differs, allowing dependent features to
    /// be skipped.
    class ResolvedAddress
    {
    public:
        /// Stores the symbol description for startup resolution.
        ///
        /// @param symbolName Name whose backing storage outlives this descriptor.
        /// @param usaSite Location in the USA release with optional expected code.
        /// @param symbolKind Classification as a function or data.
        constexpr ResolvedAddress(std::string_view symbolName, game::CodeSite usaSite, SymbolKind symbolKind) noexcept :
            name(symbolName),
            site(usaSite),
            kind(symbolKind)
        {
        }

        /// Keeps the address shared between the runtime and mods.
        ResolvedAddress(const ResolvedAddress&) = delete;
        /// Preserves the identity of the registered entry.
        ResolvedAddress& operator=(const ResolvedAddress&) = delete;

        /// Reads the name used by the symbol table.
        ///
        /// @return Borrowed name such as `FrontEnd::draw`.
        constexpr std::string_view GetName() const noexcept
        {
            return name;
        }

        /// Retrieves the evidence used for resolution.
        ///
        /// @return USA site owned by this descriptor.
        constexpr const game::CodeSite& GetSite() const noexcept
        {
            return site;
        }

        /// Identifies whether the entry denotes code or data.
        ///
        /// @return Kind supplied at construction.
        constexpr SymbolKind GetKind() const noexcept
        {
            return kind;
        }

        /// Reads the address selected during startup.
        ///
        /// @return Address in the running release, or zero if unresolved.
        bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        /// Checks whether resolution supplied a nonzero address.
        ///
        /// @return True when a mapped location is available.
        explicit operator bool() const noexcept
        {
            return address != 0;
        }

        /// Maps the USA site and verifies any identifying bytes during runtime startup.
        ///
        /// Code mismatches are logged and clear the stored address.
        ///
        /// @param code Search over the loaded title image.
        /// @return True if the resulting location is nonzero.
        FOUNDRY_API bool Resolve(const game::CodeSearch& code);

    private:
        std::string_view name;            ///< Borrowed symbol table name.
        game::CodeSite site;              ///< USA location and expected code, if any.
        SymbolKind kind;                  ///< Code or data classification.
        bjit::guest::Address address = 0; ///< Resolved title address, zero before resolution or after failure.
    };
}
