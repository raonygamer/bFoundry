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
    // What GFunction's and GPointer's Resolved share: something of the game the runtime has
    // inventoried, in namespace black, by its name, at its place in the USA release and,
    // once the runtime has started, at its address in the release being run. Where its site
    // has code, that code shows it is there, and it stays null where the code differs, so
    // that what needs it is left out. Neither copied nor moved: it is the one the runtime and
    // the mods share.
    class ResolvedAddress
    {
    public:
        constexpr ResolvedAddress(std::string_view symbolName, game::CodeSite usaSite, SymbolKind symbolKind) noexcept :
            name(symbolName),
            site(usaSite),
            kind(symbolKind)
        {
        }

        ResolvedAddress(const ResolvedAddress&) = delete;
        ResolvedAddress& operator=(const ResolvedAddress&) = delete;

        // As the runtime names it in the symbol table, as "FrontEnd::draw".
        constexpr std::string_view GetName() const noexcept
        {
            return name;
        }

        constexpr const game::CodeSite& GetSite() const noexcept
        {
            return site;
        }

        constexpr SymbolKind GetKind() const noexcept
        {
            return kind;
        }

        // Where it is in the release being run, or 0.
        bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        explicit operator bool() const noexcept
        {
            return address != 0;
        }

        // For the runtime as it starts: its place in the release being run, where its site's
        // code, if it has any, is there; logged where it differs.
        FOUNDRY_API bool Resolve(const game::CodeSearch& code);

    private:
        std::string_view name;
        game::CodeSite site;
        SymbolKind kind;
        bjit::guest::Address address = 0;
    };
}
