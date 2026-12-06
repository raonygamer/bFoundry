#include <blackout/game/GameFunction.hpp>

#include <blackout/game/CodeSearch.hpp>

#include <span>

namespace blackout::game
{
    bool GameSymbol::locate(const CodeSearch& code)
    {
        m_Address = present(code, m_Name, std::span(&m_Site, 1)) ? bjit::Address{ m_Site.Address } : 0;
        return m_Address != 0;
    }
}
