#include <foundry/game/CodeSite.hpp>

#include <foundry/game/CodeSearch.hpp>

#include <foundry/Logger.hpp>

namespace foundry::game
{
    bool present(const CodeSearch& code, std::string_view fix, std::span<const CodeSite> sites)
    {
        for (const CodeSite& site : sites)
        {
            if (!code.matches(site.Address, site.Code))
            {
                Logger::warn("game: {} disabled: code at {:#010x} differs", fix, bjit::guest::Address{ site.Address });
                return false;
            }
        }
        return true;
    }
}
