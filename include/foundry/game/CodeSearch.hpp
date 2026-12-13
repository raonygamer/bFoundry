#pragma once

#include <foundry/Export.hpp>

#include <bjit/guest/Memory.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

namespace bjit::guest
{
    class Machine;
}

/// Locating and verifying BLACK's code and looking up its script and text identifiers.
namespace foundry::game
{
    /// Finds the title's code by its bytes, in the loaded sections of the image, so that what bRunner changes in
    /// the game's code is where it expects. Signatures are in libhat's notation, with ? for each byte that may
    /// differ.
    class FOUNDRY_API CodeSearch
    {
    public:
        /// Searches the executable loaded by a particular machine.
        ///
        /// @param guestMachine Machine whose loaded sections are queried, borrowed for the search object's
        ///        lifetime.
        explicit CodeSearch(const bjit::guest::Machine& guestMachine) :
            machine(guestMachine)
        {
        }

        /// Searches a loaded section for exactly one match.
        ///
        /// Invalid patterns and missing or ambiguous matches are logged.
        ///
        /// @param section Exact XBE section name.
        /// @param signature Byte pattern in libhat notation.
        /// @param offset Signed displacement from the start of the match.
        /// @return The match address plus @p offset, or no value if the image, section or unique match is
        ///         unavailable.
        std::optional<bjit::guest::Address> Find(std::string_view section, std::string_view signature, std::int32_t offset = 0) const;

        /// Compares a pattern at a known address without scanning the image.
        ///
        /// @param address Start of the bytes in guest memory.
        /// @param signature Byte pattern in libhat notation.
        /// @return True only if the entire pattern lies in one loaded section and all masked bytes match. Invalid
        ///         signatures are logged and return false.
        bool Matches(bjit::guest::Address address, std::string_view signature) const;

    private:
        const bjit::guest::Machine& machine; ///< Supplies the current image and each section's load state.
    };
}
