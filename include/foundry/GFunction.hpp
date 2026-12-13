#pragma once

#include <foundry/GPointer.hpp>
#include <foundry/ResolvedAddress.hpp>
#include <foundry/Title.hpp>

#include <bjit/guest/HostCall.hpp>

#include <array>
#include <bit>
#include <concepts>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>

namespace foundry
{
    template <typename Signature>
    class GFunction;

    // A parameter of a title function's signature that it takes in register Where rather
    // than on the stack, as T: GFunction<R(InRegister<bjit::guest::Register::EAX, GPointer<const
    // char>>, int)> is called as f(name, 1), the name in EAX and 1 pushed. Of 32 bits at
    // most.
    template <bjit::guest::Register Where, typename T>
    struct InRegister
    {
        using Type = T;
        static constexpr bjit::guest::Register Register = Where;
    };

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

        template <typename T>
        inline constexpr bool IsInRegister = false;
        template <bjit::guest::Register Where, typename T>
        inline constexpr bool IsInRegister<InRegister<Where, T>> = true;

        // A parameter of a title function's signature: an argument on the stack, or one in a
        // register.
        template <typename T>
        concept TitleParameter = TitleArgument<T> || (IsInRegister<T> && TitleArgument<typename T::Type> && sizeof(typename T::Type) <= 4);

        // What a parameter is passed as.
        template <typename T>
        struct ParameterType
        {
            using Type = T;
        };

        template <bjit::guest::Register Where, typename T>
        struct ParameterType<InRegister<Where, T>>
        {
            using Type = T;
        };

        template <typename T>
        using ParameterOf = typename ParameterType<T>::Type;

        // The 32-bit stack slots a parameter takes: none in a register.
        template <TitleParameter T>
        inline constexpr std::uint32_t StackWords = IsInRegister<T> ? 0 : ArgumentWords<ParameterOf<T>>;

        // Of the parameters, those in registers.
        template <TitleParameter... Parameters>
        inline constexpr std::size_t RegisterCount = (std::size_t{ 0 } + ... + (IsInRegister<Parameters> ? 1 : 0));

        // The stack slots the parameters take.
        template <TitleParameter... Parameters>
        inline constexpr std::uint32_t StackWordCount = (std::uint32_t{ 0 } + ... + StackWords<Parameters>);

        template <TitleArgument T>
        constexpr std::uint64_t PackArgument(T value) noexcept
        {
            if constexpr (IsTitleAddress<T>)
            {
                return value.GetAddress();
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

        // An argument from its packed words.
        template <TitleArgument T>
        T UnpackArgument(std::uint64_t value) noexcept
        {
            if constexpr (IsTitleAddress<T>)
            {
                return T(static_cast<bjit::guest::Address>(value));
            }
            else if constexpr (std::same_as<T, float>)
            {
                return std::bit_cast<float>(static_cast<std::uint32_t>(value));
            }
            else if constexpr (std::same_as<T, double>)
            {
                return std::bit_cast<double>(value);
            }
            else if constexpr (std::same_as<T, bool>)
            {
                return static_cast<std::uint8_t>(value) != 0;
            }
            else
            {
                return static_cast<T>(value);
            }
        }

        template <TitleResult T>
        T UnpackResult(const bjit::guest::CallResult& result) noexcept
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

        // Calls the title function at address with arguments, as the parameters place them.
        template <TitleResult R, TitleParameter... Parameters>
        R CallTitle(bjit::guest::Address address, ParameterOf<Parameters>... arguments)
        {
            std::array<std::uint32_t, StackWordCount<Parameters...>> stack = {};
            std::array<bjit::guest::RegisterValue, RegisterCount<Parameters...>> registers = {};
            [[maybe_unused]] std::size_t word = 0;
            [[maybe_unused]] std::size_t held = 0;
            [[maybe_unused]] const auto place = [&]<typename Parameter>(ParameterOf<Parameter> argument)
            {
                const std::uint64_t value = PackArgument(argument);
                if constexpr (IsInRegister<Parameter>)
                {
                    registers[held++] = { Parameter::Register, static_cast<std::uint32_t>(value) };
                }
                else
                {
                    stack[word++] = static_cast<std::uint32_t>(value);
                    if constexpr (ArgumentWords<ParameterOf<Parameter>> == 2)
                    {
                        stack[word++] = static_cast<std::uint32_t>(value >> 32);
                    }
                }
            };
            (place.template operator()<Parameters>(arguments), ...);
            bjit::guest::Machine* const machine = TitleMachine;
            if (!machine || !address)
            {
                throw TitleCallEnded();
            }
            const bjit::guest::CallResult result = machine->Call(address, stack, registers);
            if (result.Status != bjit::guest::CallStatus::Returned)
            {
                throw TitleCallEnded();
            }
            if constexpr (!std::is_void_v<R>)
            {
                return UnpackResult<R>(result);
            }
        }
    }

    // A title function, called from any host thread as a host function is: on a title
    // thread from a hook, it runs on that thread, which goes on as it was; on any other,
    // through bJIT's attached threads. The arguments go on the stack as stdcall and cdecl
    // expect, but for those its signature takes InRegister, which go in their registers.
    // Throws TitleCallEnded where the call does not return. Needs Mod::initialize.
    template <detail::TitleResult R, detail::TitleParameter... Parameters>
    class GFunction<R(Parameters...)>
    {
    public:
        class Resolved;

        // The 32-bit stack slots its arguments take.
        static constexpr std::uint32_t ArgumentWords = detail::StackWordCount<Parameters...>;

        constexpr GFunction() noexcept = default;

        constexpr GFunction(std::nullptr_t) noexcept
        {
        }

        explicit constexpr GFunction(bjit::guest::Address entry) noexcept :
            address(entry)
        {
        }

        constexpr bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        explicit constexpr operator bool() const noexcept
        {
            return address != 0;
        }

        friend constexpr bool operator==(GFunction, GFunction) noexcept = default;

        R operator()(detail::ParameterOf<Parameters>... arguments) const
        {
            return detail::CallTitle<R, Parameters...>(address, arguments...);
        }

    private:
        bjit::guest::Address address = 0;
    };

    // One of the game's functions the runtime has inventoried, in namespace black, resolved
    // as the runtime starts to its address in the release being run, with its calling
    // convention: called as the GFunction is, and hooked through HookGroup without
    // repeating it. Its signature names the arguments it takes in registers (InRegister).
    template <detail::TitleResult R, detail::TitleParameter... Parameters>
    class GFunction<R(Parameters...)>::Resolved : public detail::ResolvedAddress
    {
    public:
        using Signature = R(Parameters...);

        constexpr Resolved(std::string_view symbolName, bjit::guest::CallingConvention callingConvention, game::CodeSite usaSite) noexcept :
            ResolvedAddress(symbolName, usaSite, SymbolKind::Function),
            convention(callingConvention)
        {
        }

        constexpr bjit::guest::CallingConvention GetConvention() const noexcept
        {
            return convention;
        }

        // Null where it is not located.
        GFunction GetFunction() const noexcept
        {
            return GFunction(GetAddress());
        }

        R operator()(detail::ParameterOf<Parameters>... arguments) const
        {
            return GetFunction()(arguments...);
        }

    private:
        bjit::guest::CallingConvention convention;
    };

    // A variadic title function, as the C library's: cdecl, its fixed parameters as
    // GFunction's, then the arguments a call passes after them, placed on the stack by their
    // types: GFunction<void(GPointer<const char>, ...)> is called as f(format, 1, 2.0).
    template <detail::TitleResult R, detail::TitleParameter... Parameters>
    class GFunction<R(Parameters..., ...)>
    {
    public:
        class Resolved;

        constexpr GFunction() noexcept = default;

        constexpr GFunction(std::nullptr_t) noexcept
        {
        }

        explicit constexpr GFunction(bjit::guest::Address entry) noexcept :
            address(entry)
        {
        }

        constexpr bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        explicit constexpr operator bool() const noexcept
        {
            return address != 0;
        }

        friend constexpr bool operator==(GFunction, GFunction) noexcept = default;

        template <detail::TitleArgument... Extra>
        R operator()(detail::ParameterOf<Parameters>... arguments, Extra... extra) const
        {
            return detail::CallTitle<R, Parameters..., Extra...>(address, arguments..., extra...);
        }

    private:
        bjit::guest::Address address = 0;
    };

    // One of the game's variadic functions, as GFunction<R(Parameters...)>::Resolved is one
    // of its others. Always cdecl, so that the caller takes its arguments off.
    template <detail::TitleResult R, detail::TitleParameter... Parameters>
    class GFunction<R(Parameters..., ...)>::Resolved : public detail::ResolvedAddress
    {
    public:
        using Signature = R(Parameters..., ...);

        constexpr Resolved(std::string_view symbolName, game::CodeSite usaSite) noexcept :
            ResolvedAddress(symbolName, usaSite, SymbolKind::Function)
        {
        }

        static constexpr bjit::guest::CallingConvention GetConvention() noexcept
        {
            return bjit::guest::CallingConvention::Cdecl;
        }

        // Null where it is not located.
        GFunction GetFunction() const noexcept
        {
            return GFunction(GetAddress());
        }

        template <detail::TitleArgument... Extra>
        R operator()(detail::ParameterOf<Parameters>... arguments, Extra... extra) const
        {
            return GetFunction()(arguments..., extra...);
        }
    };

    static_assert(sizeof(GFunction<void()>) == 4 && std::is_trivially_copyable_v<GFunction<void()>>);

    namespace detail
    {
        template <typename T>
        concept ResolvedFunction = std::same_as<T, typename GFunction<typename T::Signature>::Resolved>;
    }
}
