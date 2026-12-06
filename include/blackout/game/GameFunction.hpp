#pragma once

#include <blackout/Export.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/game/CodeSite.hpp>

#include <bjit/HostCall.hpp>

#include <cstdint>
#include <initializer_list>
#include <string_view>

namespace blackout::game
{
    // A function of the game the runtime has inventoried, in namespace black: its name, its
    // place in the USA release with the code that shows it is there, and, once the runtime
    // has started, its address in the release being run. Null where the code there differs,
    // so that what needs it is left out. Neither copied nor moved: it is the one the runtime
    // and the mods share.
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

    template <typename Signature, bjit::CallingConvention Convention>
    class GameFunction;

    // One whose signature and calling convention are known. Called as a GFunction is, and
    // hooked through HookGroup with neither repeated. Arguments a function takes in
    // registers are set with withRegisters; its comment names them.
    template <detail::TitleResult R, detail::TitleArgument... Arguments, bjit::CallingConvention Convention>
    class GameFunction<R(Arguments...), Convention> : public GameSymbol
    {
    public:
        using Signature = R(Arguments...);

        static constexpr bjit::CallingConvention CallingConvention = Convention;
        // The 32-bit stack slots its arguments take.
        static constexpr std::uint32_t ArgumentWords = (std::uint32_t{ 0 } + ... + detail::ArgumentWords<Arguments>);

        using GameSymbol::GameSymbol;

        // Null where it is not located.
        GFunction<Signature> function() const noexcept
        {
            return GFunction<Signature>(address());
        }

        R operator()(Arguments... arguments) const
        {
            return function()(arguments...);
        }

        R withRegisters(std::initializer_list<bjit::RegisterValue> registers, Arguments... arguments) const
        {
            return function().withRegisters(registers, arguments...);
        }
    };
}
