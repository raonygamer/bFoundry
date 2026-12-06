#include <blackout/ResolvedAddress.hpp>

#include <blackout/game/CodeSearch.hpp>

#include <span>

namespace blackout::detail
{
    bool ResolvedAddress::resolve(const game::CodeSearch& code)
    {
        const bool there = m_Site.Code.empty() || game::present(code, m_Name, std::span(&m_Site, 1));
        m_Address = there ? bjit::Address{ m_Site.Address } : 0;
        return m_Address != 0;
    }
}
