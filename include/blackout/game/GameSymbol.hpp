#pragma once

#include <blackout/Export.hpp>

#include <blackout/game/CodeSite.hpp>

#include <bjit/Memory.hpp>

#include <string_view>

namespace blackout::game
{
    // Something of the game the runtime has inventoried, in namespace black: its name, its
    // place in the USA release with the code that shows it is there, and, once the runtime
    // has started, its address in the release being run. Null where the code there differs,
    // so that what needs it is left out. Neither copied nor moved: it is the one the runtime
    // and the mods share. A function whose signature is known is a GFunction's Resolved.
    class GameSymbol
    {
    public:
        constexpr GameSymbol(std::string_view name, CodeSite site) noexcept :
            m_Name(name),
            m_Site(site)
        {
        }

        GameSymbol(const GameSymbol&) = delete;
        GameSymbol& operator=(const GameSymbol&) = delete;

        // As the runtime names it in the symbol table, as "FrontEnd::draw".
        constexpr std::string_view name() const noexcept
        {
            return m_Name;
        }

        constexpr const CodeSite& site() const noexcept
        {
            return m_Site;
        }

        // Where it is in the release being run, or 0.
        bjit::Address address() const noexcept
        {
            return m_Address;
        }

        explicit operator bool() const noexcept
        {
            return m_Address != 0;
        }

        // For the runtime as it starts: finds it in the release being run, where its code is
        // the site's; logged where it differs.
        BLACKOUT_API bool locate(const CodeSearch& code);

    private:
        std::string_view m_Name;
        CodeSite m_Site;
        bjit::Address m_Address = 0;
    };
}
