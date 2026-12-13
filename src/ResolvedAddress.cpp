#include <foundry/ResolvedAddress.hpp>

#include <foundry/game/CodeSearch.hpp>

#include <span>

namespace foundry::detail
{
    bool ResolvedAddress::Resolve(const game::CodeSearch& code)
    {
        const bool there = site.Code.empty() || game::Present(code, name, std::span(&site, 1));
        address = there ? bjit::guest::Address{ site.Address } : 0;
        return address != 0;
    }
}
