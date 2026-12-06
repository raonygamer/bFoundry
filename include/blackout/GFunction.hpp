#pragma once

#include <blackout/GPointer.hpp>
#include <blackout/ResolvedAddress.hpp>
#include <blackout/Title.hpp>

#include <bjit/HostCall.hpp>

#include <array>
#include <bit>
#include <concepts>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <type_traits>

namespace blackout
{
    template <typename Signature>
    class GFunction;

    namespace detail
    {
        template <typename T>
        inline constexpr bool IsTitleAddress = false;
        template <typename T>
        inline constexpr bool IsTitleAddress<GPointer<T>> = true;
        template <typename T>
        inline constexpr bool IsTitleAddress<GFunction<T>> = true;

        // What a title function takes on its stack.
        template <typename T>
        concept TitleArgument = IsTitleAddress<T> || ((std::is_integral_v<T> || std::is_enum_v<T>) && sizeof(T) <= 8) || std::same_as<T, float> || std::same_as<T, double>;

        // What a title function returns in EAX, or EDX:EAX. Results in x87's ST(0) are not
        // returned by bJIT's calls.
        template <typename T>
        concept TitleResult = std::is_void_v<T> || IsTitleAddress<T> || ((std::is_integral_v<T> || std::is_enum_v<T>) && sizeof(T) <= 8);

        // The 32-bit stack slots an argument takes.
        template <TitleArgument T>
        inline constexpr std::uint32_t ArgumentWords = (sizeof(T) + 3) / 4;

        template <TitleArgument T>
        constexpr std::uint64_t packArgument(T value) noexcept
        {
            if constexpr (IsTitleAddress<T>)
            {
                return value.address();
            }
            else if constexpr (std::same_as<T, float>)
            {
                return std::bit_cast<std::uint32_t>(value);
            }
            else if constexpr (std::same_as<T, double>)
            {
                return std::bit_cast<std::uint64_t>(value);
            }
            else
            {
                return static_cast<std::uint64_t>(value);
            }
        }

        template <TitleResult T>
        T unpackResult(const bjit::TitleCallResult& result) noexcept
        {
            if constexpr (IsTitleAddress<T>)
            {
                return T(result.EAX);
            }
            else if constexpr (std::same_as<T, bool>)
            {
                return static_cast<std::uint8_t>(result.EAX) != 0;
            }
            else if constexpr (sizeof(T) == 8)
            {
                return static_cast<T>(static_cast<std::uint64_t>(result.EDX) << 32 | result.EAX);
            }
            else
            {
                return static_cast<T>(result.EAX);
            }
        }
    }

    // A title function, called from any host thread as a host function is: on a title
    // thread from a hook, it runs on that thread, which goes on as it was; on any other,
    // through bJIT's attached threads. The arguments go on the stack as stdcall and cdecl
    // expect, and withRegisters sets those a function takes in registers. Throws
    // TitleCallEnded where the call does not return. Needs Mod::initialize.
    template <detail::TitleResult R, detail::TitleArgument... Arguments>
    class GFunction<R(Arguments...)>
    {
    public:
        class Resolved;

        // The 32-bit stack slots its arguments take.
        static constexpr std::uint32_t ArgumentWords = (std::uint32_t{ 0 } + ... + detail::ArgumentWords<Arguments>);

        constexpr GFunction() noexcept = default;

        constexpr GFunction(std::nullptr_t) noexcept
        {
        }

        explicit constexpr GFunction(bjit::Address address) noexcept :
            m_Address(address)
        {
        }

        constexpr bjit::Address address() const noexcept
        {
            return m_Address;
        }

        explicit constexpr operator bool() const noexcept
        {
            return m_Address != 0;
        }

        friend constexpr bool operator==(GFunction, GFunction) noexcept = default;

        R operator()(Arguments... arguments) const
        {
            return withRegisters({}, arguments...);
        }

        R withRegisters(std::initializer_list<bjit::RegisterValue> registers, Arguments... arguments) const
        {
            constexpr std::size_t Words = (std::size_t{ 0 } + ... + detail::ArgumentWords<Arguments>);
            std::array<std::uint32_t, Words> stack = {};
            if constexpr (Words != 0)
            {
                std::size_t index = 0;
                const auto push = [&]<typename T>(T argument)
                {
                    const std::uint64_t value = detail::packArgument(argument);
                    stack[index++] = static_cast<std::uint32_t>(value);
                    if constexpr (sizeof(T) == 8)
                    {
                        stack[index++] = static_cast<std::uint32_t>(value >> 32);
                    }
                };
                (push(arguments), ...);
            }
            bjit::Recompiler* const recompiler = detail::s_TitleRecompiler;
            if (!recompiler || !m_Address)
            {
                throw TitleCallEnded();
            }
            const bjit::TitleCallResult result = recompiler->call(m_Address, stack, std::span(registers.begin(), registers.size()));
            if (result.Status != bjit::TitleCallStatus::Returned)
            {
                throw TitleCallEnded();
            }
            if constexpr (!std::is_void_v<R>)
            {
                return detail::unpackResult<R>(result);
            }
        }

    private:
        bjit::Address m_Address = 0;
    };

    // One of the game's functions the runtime has inventoried, in namespace black, resolved
    // as the runtime starts to its address in the release being run, with its calling
    // convention: called as the GFunction is, and hooked through HookGroup without
    // repeating it. Arguments it takes in registers are set with withRegisters; its comment
    // names them.
    template <detail::TitleResult R, detail::TitleArgument... Arguments>
    class GFunction<R(Arguments...)>::Resolved : public detail::ResolvedAddress
    {
    public:
        using Signature = R(Arguments...);

        constexpr Resolved(std::string_view name, bjit::CallingConvention convention, game::CodeSite site) noexcept :
            ResolvedAddress(name, site, SymbolKind::Function),
            m_Convention(convention)
        {
        }

        constexpr bjit::CallingConvention convention() const noexcept
        {
            return m_Convention;
        }

        // Null where it is not located.
        GFunction function() const noexcept
        {
            return GFunction(address());
        }

        R operator()(Arguments... arguments) const
        {
            return function()(arguments...);
        }

        R withRegisters(std::initializer_list<bjit::RegisterValue> registers, Arguments... arguments) const
        {
            return function().withRegisters(registers, arguments...);
        }

    private:
        bjit::CallingConvention m_Convention;
    };

    static_assert(sizeof(GFunction<void()>) == 4 && std::is_trivially_copyable_v<GFunction<void()>>);

    namespace detail
    {
        template <typename T>
        concept ResolvedFunction = std::same_as<T, typename GFunction<typename T::Signature>::Resolved>;
    }
}
