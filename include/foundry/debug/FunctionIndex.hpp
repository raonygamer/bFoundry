#pragma once

#include <bjit/guest/Machine.hpp>
#include <foundry/Export.hpp>

#include <map>
#include <span>
#include <string>
#include <vector>

namespace foundry
{
    class GSymbolTable;
}

/// Live translation inspection for both the window and HTTP debugger.
namespace foundry::debug
{
    /// One potential entry in loaded executable memory.
    struct FunctionEntry
    {
        bjit::guest::Address Address; ///< First guest byte.
        std::string Name;             ///< Symbol or generated address label.
        std::string_view Source;      ///< Evidence for treating the address as code.
        bool Cached;                  ///< A normal translation existed when queried.
    };

    /// Immutable copy of loaded code for searching, independent of section unloads.
    class FOUNDRY_API FunctionIndex
    {
    public:
        using Address = bjit::guest::Address; ///< Guest instruction address.

        /// Builds a snapshot from the title, resolved symbols, hooks and relative calls.
        /// @param cpu Running guest.
        /// @param symbols Registered mod and game symbols.
        FunctionIndex(bjit::guest::Machine& cpu, const GSymbolTable& symbols);

        /// @param query Case-insensitive name, hexadecimal address or libhat pattern after "sig ".
        /// @param error Diagnostic for malformed queries.
        /// @return Ordered matches. Byte hits are bounded and can be inside a function.
        std::vector<FunctionEntry> Search(std::string_view query, std::string& error) const;

        /// @param at Address to check.
        /// @return Executable bytes from that address through the end of its loaded section.
        std::span<const std::byte> Code(Address at) const;

        /// @param at Potential transfer destination.
        /// @return Whether this is a known or inferred function boundary.
        bool IsEntry(Address at) const;

        /// @param at Address of interest.
        /// @return An assigned name or an empty view.
        std::string_view Name(Address at) const;

    private:
        /// A loaded executable section.
        struct Section
        {
            Address Start;                ///< First guest byte.
            std::vector<std::byte> Bytes; ///< Code at snapshot time.
        };

        /// Evidence for an entry, in preference order.
        struct Definition
        {
            std::string Name;        ///< Empty for inferred addresses.
            std::string_view Source; ///< Stable evidence label.
        };

        /// @param at Valid executable address.
        /// @param source Default evidence if unknown.
        /// @return A result including current cache status.
        FunctionEntry Describe(Address at, std::string_view source) const;

        bjit::guest::Machine& machine;           ///< Supplies current cache state.
        std::vector<Section> sections;           ///< Code snapshot.
        std::map<Address, Definition> functions; ///< Stable address order.
    };
}
