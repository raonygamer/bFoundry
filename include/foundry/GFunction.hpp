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
    /// Typed address of a callable title function.
    ///
    /// @tparam Signature Function type describing the result and argument locations.
    template <typename Signature>
    class GFunction;

    /// Marks a title parameter passed in a specified register.
    ///
    /// For example, call `GFunction<R(InRegister<bjit::guest::Register::EAX, GPointer<const char>>, int)>` as
    /// `f(name, 1)` to put the name in EAX and push 1.
    ///
    /// @tparam Where Title register carrying the argument.
    /// @tparam T Argument type of at most 32 bits.
    template <bjit::guest::Register Where, typename T>
    struct InRegister
    {
        /// Argument type seen by host callers.
        using Type = T;
        static constexpr bjit::guest::Register Register = Where; ///< Register used by the title for this argument.
    };

    namespace detail
    {
        /// Identifies wrappers that carry a title address.
        ///
        /// @tparam T Candidate argument or result type.
        template <typename T>
        inline constexpr bool IsTitleAddress = false;
        /// Recognizes a title data pointer.
        ///
        /// @tparam T Pointed-to type.
        template <typename T>
        inline constexpr bool IsTitleAddress<GPointer<T>> = true;
        /// Recognizes a title code pointer.
        ///
        /// @tparam T Function signature.
        template <typename T>
        inline constexpr bool IsTitleAddress<GFunction<T>> = true;

        /// Type passed as one or two title stack words.
        ///
        /// @tparam T Candidate argument type.
        template <typename T>
        concept TitleArgument = IsTitleAddress<T> || ((std::is_integral_v<T> || std::is_enum_v<T>) && sizeof(T) <= 8) || std::same_as<T, float> || std::same_as<T, double>;

        /// Type returned through EAX or the EDX and EAX pair, or void.
        ///
        /// bJIT calls do not return x87 ST(0) results.
        ///
        /// @tparam T Candidate result type.
        template <typename T>
        concept TitleResult = std::is_void_v<T> || IsTitleAddress<T> || ((std::is_integral_v<T> || std::is_enum_v<T>) && sizeof(T) <= 8);

        /// Number of 32-bit stack slots occupied by one argument.
        ///
        /// @tparam T Unwrapped argument type.
        template <TitleArgument T>
        inline constexpr std::uint32_t ArgumentWords = (sizeof(T) + 3) / 4;

        /// Tests whether a parameter explicitly designates a register.
        ///
        /// @tparam T Parameter as written in the title signature.
        template <typename T>
        inline constexpr bool IsInRegister = false;
        /// Recognizes a register annotation.
        ///
        /// @tparam Where Register assigned by the signature.
        /// @tparam T Argument value type.
        template <bjit::guest::Register Where, typename T>
        inline constexpr bool IsInRegister<InRegister<Where, T>> = true;

        /// Stack argument or explicitly assigned register argument of at most one word.
        ///
        /// @tparam T Candidate signature parameter.
        template <typename T>
        concept TitleParameter = TitleArgument<T> || (IsInRegister<T> && TitleArgument<typename T::Type> && sizeof(typename T::Type) <= 4);

        /// Selects the host argument type for a title parameter.
        ///
        /// @tparam T Parameter with any placement annotation.
        template <typename T>
        struct ParameterType
        {
            /// Value type of a stack argument.
            using Type = T;
        };

        /// Removes register placement from the host argument type.
        ///
        /// @tparam Where Register used for the title call.
        /// @tparam T Underlying value type.
        template <bjit::guest::Register Where, typename T>
        struct ParameterType<InRegister<Where, T>>
        {
            /// Value passed to host code without the register annotation.
            using Type = T;
        };

        /// Host value type corresponding to a title parameter.
        ///
        /// @tparam T Parameter as written in the title signature.
        template <typename T>
        using ParameterOf = typename ParameterType<T>::Type;

        /// Stack slots required by a parameter, zero for explicit registers.
        ///
        /// @tparam T Parameter with its placement annotation.
        template <TitleParameter T>
        inline constexpr std::uint32_t StackWords = IsInRegister<T> ? 0 : ArgumentWords<ParameterOf<T>>;

        /// Number of explicit register assignments needed for a title call.
        ///
        /// @tparam Parameters Parameters of the title signature.
        template <TitleParameter... Parameters>
        inline constexpr std::size_t RegisterCount = (std::size_t{ 0 } + ... + (IsInRegister<Parameters> ? 1 : 0));

        /// Total argument words to put on the title stack.
        ///
        /// @tparam Parameters Parameters of the title signature.
        template <TitleParameter... Parameters>
        inline constexpr std::uint32_t StackWordCount = (std::uint32_t{ 0 } + ... + StackWords<Parameters>);

        /// Encodes an argument as title words, preserving floating-point bits and 32-bit addresses.
        ///
        /// @tparam T Unwrapped argument type.
        /// @param value Value to pass to the title.
        /// @return Packed bits with the first word in the low half.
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

        /// Reconstructs a host value from packed title words.
        ///
        /// @tparam T Unwrapped argument type.
        /// @param value Packed words with the first argument word in the low half.
        /// @return Decoded argument, using only the low byte for a boolean.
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

        /// Decodes a title result from EAX or the EDX and EAX pair.
        ///
        /// @tparam T Non-void result type.
        /// @param result Register state after a normal return.
        /// @return Return value with booleans read from the low byte of EAX.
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

        /// Places arguments on the stack or in named registers and calls the title through bJIT.
        ///
        /// @throws TitleCallEnded if the module lacks a machine, the address is null or the call does not return.
        /// @tparam R Title result type.
        /// @tparam Parameters Parameter types with any register assignments.
        /// @param address Function entry in the running release.
        /// @param arguments Values in signature order.
        /// @return Decoded result for a non-void function.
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

    /// Callable 32-bit entry point for a fixed-signature title function.
    ///
    /// After Mod::Initialize, a call from a title hook runs on that title thread and resumes the hook on return.
    /// Other host threads use bJIT's attached threads. Arguments use the stdcall or cdecl stack layout except for
    /// parameters marked InRegister.
    ///
    /// @tparam R Title result type.
    /// @tparam Parameters Title parameters including explicit register locations.
    template <detail::TitleResult R, detail::TitleParameter... Parameters>
    class GFunction<R(Parameters...)>
    {
    public:
        class Resolved;

        /// Number of 32-bit stack slots used by the function's arguments.
        static constexpr std::uint32_t ArgumentWords = detail::StackWordCount<Parameters...>;

        /// Creates an empty function pointer.
        constexpr GFunction() noexcept = default;

        /// Converts nullptr to an empty title function pointer.
        constexpr GFunction(std::nullptr_t) noexcept
        {
        }

        /// Wraps a title entry address without inspecting the code.
        ///
        /// @param entry Entry in the running release.
        explicit constexpr GFunction(bjit::guest::Address entry) noexcept :
            address(entry)
        {
        }

        /// Reads the stored entry point.
        ///
        /// @return Title address or zero for null.
        constexpr bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        /// Tests whether an entry address is present.
        ///
        /// @return True for a nonzero address.
        explicit constexpr operator bool() const noexcept
        {
            return address != 0;
        }

        /// Compares two title function pointers.
        ///
        /// @return True when the entry addresses agree.
        friend constexpr bool operator==(GFunction, GFunction) noexcept = default;

        /// Calls the title function with the signature's argument layout.
        ///
        /// @throws TitleCallEnded for an unavailable function or machine, or if the call does not return.
        /// @param arguments Values in declaration order.
        /// @return Decoded title result for a non-void signature.
        R operator()(detail::ParameterOf<Parameters>... arguments) const
        {
            return detail::CallTitle<R, Parameters...>(address, arguments...);
        }

    private:
        bjit::guest::Address address = 0; ///< Entry address in title space, zero for null.
    };

    /// Function inventoried in namespace black with its signature and calling convention.
    ///
    /// Startup locates its address in the active release. The recorded ABI allows HookGroup to install a
    /// replacement without repeating the convention or explicit register assignments.
    ///
    /// @tparam R Title result type.
    /// @tparam Parameters Parameters including register locations.
    template <detail::TitleResult R, detail::TitleParameter... Parameters>
    class GFunction<R(Parameters...)>::Resolved : public detail::ResolvedAddress
    {
    public:
        /// Fixed signature used for type checking hooks and calls.
        using Signature = R(Parameters...);

        /// Records a function to resolve when the runtime starts.
        ///
        /// @param symbolName Symbol name backed by storage that outlives this entry.
        /// @param callingConvention Convention used by the title function.
        /// @param usaSite USA location and any identifying code bytes.
        constexpr Resolved(std::string_view symbolName, bjit::guest::CallingConvention callingConvention, game::CodeSite usaSite) noexcept :
            ResolvedAddress(symbolName, usaSite, SymbolKind::Function),
            convention(callingConvention)
        {
        }

        /// Reads the convention used for hooking.
        ///
        /// @return Calling convention supplied with the symbol.
        constexpr bjit::guest::CallingConvention GetConvention() const noexcept
        {
            return convention;
        }

        /// Obtains the function at the resolved address.
        ///
        /// @return Typed entry point, null if the function has no resolved location.
        GFunction GetFunction() const noexcept
        {
            return GFunction(GetAddress());
        }

        /// Calls the title function with the signature's argument layout.
        ///
        /// @throws TitleCallEnded for an unavailable function or machine, or if the call does not return.
        /// @param arguments Values in declaration order.
        /// @return Decoded title result for a non-void signature.
        R operator()(detail::ParameterOf<Parameters>... arguments) const
        {
            return GetFunction()(arguments...);
        }

    private:
        bjit::guest::CallingConvention convention; ///< Convention recorded for hook registration.
    };

    /// Variadic cdecl entry point with extra arguments packed according to the supplied types.
    ///
    /// Pass promoted argument types explicitly, as in `f(format, 1, 2.0)` for `GFunction<void(GPointer<const
    /// char>, ...)>`.
    ///
    /// @tparam R Title result type.
    /// @tparam Parameters Fixed parameters, including any explicit registers.
    template <detail::TitleResult R, detail::TitleParameter... Parameters>
    class GFunction<R(Parameters..., ...)>
    {
    public:
        class Resolved;

        /// Creates an empty function pointer.
        constexpr GFunction() noexcept = default;

        /// Converts nullptr to an empty title function pointer.
        constexpr GFunction(std::nullptr_t) noexcept
        {
        }

        /// Wraps a title entry address without inspecting the code.
        ///
        /// @param entry Entry in the running release.
        explicit constexpr GFunction(bjit::guest::Address entry) noexcept :
            address(entry)
        {
        }

        /// Reads the stored entry point.
        ///
        /// @return Title address or zero for null.
        constexpr bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        /// Tests whether an entry address is present.
        ///
        /// @return True for a nonzero address.
        explicit constexpr operator bool() const noexcept
        {
            return address != 0;
        }

        /// Compares two title function pointers.
        ///
        /// @return True when the entry addresses agree.
        friend constexpr bool operator==(GFunction, GFunction) noexcept = default;

        /// Calls a variadic title function with additional stack arguments.
        ///
        /// @throws TitleCallEnded for an unavailable function or machine, or if the call does not return.
        /// @tparam Extra Types used to pack trailing arguments.
        /// @param arguments Fixed arguments in declaration order.
        /// @param extra Trailing arguments in the types expected by the title.
        /// @return Decoded title result for a non-void signature.
        template <detail::TitleArgument... Extra>
        R operator()(detail::ParameterOf<Parameters>... arguments, Extra... extra) const
        {
            return detail::CallTitle<R, Parameters..., Extra...>(address, arguments..., extra...);
        }

    private:
        bjit::guest::Address address = 0; ///< Entry address in title space, zero for null.
    };

    /// Variadic function located at startup for the running release.
    ///
    /// @tparam R Title result type.
    /// @tparam Parameters Fixed parameters preceding the variable argument list.
    template <detail::TitleResult R, detail::TitleParameter... Parameters>
    class GFunction<R(Parameters..., ...)>::Resolved : public detail::ResolvedAddress
    {
    public:
        /// Cdecl signature including the ellipsis.
        using Signature = R(Parameters..., ...);

        /// Records a variadic function for runtime resolution.
        ///
        /// @param symbolName Symbol name backed by storage that outlives this entry.
        /// @param usaSite USA location and any identifying code bytes.
        constexpr Resolved(std::string_view symbolName, game::CodeSite usaSite) noexcept :
            ResolvedAddress(symbolName, usaSite, SymbolKind::Function)
        {
        }

        /// Selects the convention in which the caller removes the variable arguments.
        ///
        /// @return Cdecl calling convention.
        static constexpr bjit::guest::CallingConvention GetConvention() noexcept
        {
            return bjit::guest::CallingConvention::Cdecl;
        }

        /// Obtains the function at the resolved address.
        ///
        /// @return Typed entry point, null if the function has no resolved location.
        GFunction GetFunction() const noexcept
        {
            return GFunction(GetAddress());
        }

        /// Calls a variadic title function with additional stack arguments.
        ///
        /// @throws TitleCallEnded for an unavailable function or machine, or if the call does not return.
        /// @tparam Extra Types used to pack trailing arguments.
        /// @param arguments Fixed arguments in declaration order.
        /// @param extra Trailing arguments in the types expected by the title.
        /// @return Decoded title result for a non-void signature.
        template <detail::TitleArgument... Extra>
        R operator()(detail::ParameterOf<Parameters>... arguments, Extra... extra) const
        {
            return GetFunction()(arguments..., extra...);
        }
    };

    static_assert(sizeof(GFunction<void()>) == 4 && std::is_trivially_copyable_v<GFunction<void()>>);

    namespace detail
    {
        /// Recognizes a resolved title function carrying its own signature.
        ///
        /// @tparam T Candidate function descriptor.
        template <typename T>
        concept ResolvedFunction = std::same_as<T, typename GFunction<typename T::Signature>::Resolved>;
    }
}
