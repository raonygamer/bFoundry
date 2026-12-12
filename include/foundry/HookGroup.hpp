#pragma once

#include <foundry/GFunction.hpp>
#include <foundry/GSymbol.hpp>
#include <foundry/Title.hpp>

#include <bjit/guest/HostCall.hpp>
#include <bjit/hook/Manager.hpp>

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace foundry
{
    template <typename Signature>
    class GOriginal;

    // What a typed function hook runs in place of: the hook placed before it at the
    // function, or else the game's own code. Handed to the hook with the function's
    // address and the frame of the call it replaces.
    template <detail::TitleResult R, detail::TitleParameter... Parameters>
    class GOriginal<R(Parameters...)>
    {
    public:
        explicit GOriginal(bjit::guest::CallFrame& frame) noexcept :
            m_Frame(frame)
        {
        }

        GOriginal(const GOriginal&) = delete;
        GOriginal& operator=(const GOriginal&) = delete;

        // The hooked function's address.
        bjit::guest::Address address() const noexcept
        {
            return m_Frame.GetFunction();
        }

        // The hooked function, which calling runs the hooks again.
        GFunction<R(Parameters...)> function() const noexcept
        {
            return GFunction<R(Parameters...)>(address());
        }

        bjit::guest::CallFrame& frame() const noexcept
        {
            return m_Frame;
        }

        // Runs it with arguments, which take the place of the caller's, and returns its
        // result. Throws TitleCallEnded where it does not return.
        R operator()(detail::ParameterOf<Parameters>... arguments) const
        {
            [[maybe_unused]] std::uint32_t word = 0;
            [[maybe_unused]] const auto write = [&]<typename Parameter>(detail::ParameterOf<Parameter> argument)
            {
                const std::uint64_t value = detail::packArgument(argument);
                if constexpr (detail::IsInRegister<Parameter>)
                {
                    m_Frame.GetRegister(Parameter::Register) = static_cast<std::uint32_t>(value);
                    return;
                }
                else
                {
                    writeWord(word++, static_cast<std::uint32_t>(value));
                    if constexpr (detail::ArgumentWords<detail::ParameterOf<Parameter>> == 2)
                    {
                        writeWord(word++, static_cast<std::uint32_t>(value >> 32));
                    }
                }
            };
            (write.template operator()<Parameters>(arguments), ...);
            const bjit::guest::CallResult result = m_Frame.CallOriginal();
            if (result.Status != bjit::guest::CallStatus::Returned)
            {
                throw TitleCallEnded();
            }
            if constexpr (!std::is_void_v<R>)
            {
                return detail::unpackResult<R>(result);
            }
        }

    private:
        // Puts an argument's word where CallFrame::GetArgument reads it.
        void writeWord(std::uint32_t index, std::uint32_t value) const noexcept
        {
            if (m_Frame.GetConvention() == bjit::guest::CallingConvention::Fastcall)
            {
                if (index < 2)
                {
                    m_Frame.GetRegister(index == 0 ? bjit::guest::Register::ECX : bjit::guest::Register::EDX) = value;
                    return;
                }
                index -= 2;
            }
            // Above the return address.
            bjit::guest::Store<std::uint32_t>(m_Frame.GetRegister(bjit::guest::Register::ESP) + 4 + index * 4, value);
        }

        bjit::guest::CallFrame& m_Frame;
    };

    namespace detail
    {
        // A parameter's argument from the frame of the call: from its register, or from the
        // stack at word.
        template <TitleParameter T>
        ParameterOf<T> unpackParameter(bjit::guest::CallFrame& frame, std::uint32_t word) noexcept
        {
            if constexpr (IsInRegister<T>)
            {
                return unpackArgument<ParameterOf<T>>(frame.GetRegister(T::Register));
            }
            else
            {
                std::uint64_t value = frame.GetArgument(word);
                if constexpr (ArgumentWords<T> == 2)
                {
                    value |= static_cast<std::uint64_t>(frame.GetArgument(word + 1)) << 32;
                }
                return unpackArgument<T>(value);
            }
        }

        // The first stack word of each parameter.
        template <TitleParameter... Parameters>
        constexpr std::array<std::uint32_t, sizeof...(Parameters)> firstWords() noexcept
        {
            std::array<std::uint32_t, sizeof...(Parameters)> first = {};
            [[maybe_unused]] std::uint32_t word = 0;
            [[maybe_unused]] std::size_t index = 0;
            ((first[index++] = word, word += StackWords<Parameters>), ...);
            return first;
        }

        template <TitleResult R>
        void setResult(bjit::guest::CallFrame& frame, R result) noexcept
        {
            if constexpr (IsTitleAddress<R>)
            {
                frame.SetResult(result.address());
            }
            else if constexpr (sizeof(R) == 8)
            {
                frame.SetResult64(static_cast<std::uint64_t>(result));
            }
            else
            {
                frame.SetResult(static_cast<std::uint32_t>(result));
            }
        }

        // Runs a typed function hook on the frame of the call it replaces.
        template <TitleResult R, TitleParameter... Parameters, typename Hook>
        void runTypedHook(const Hook& hook, bjit::guest::CallFrame& frame)
        {
            constexpr auto First = firstWords<Parameters...>();
            GOriginal<R(Parameters...)> original(frame);
            [&]<std::size_t... Index>(std::index_sequence<Index...>)
            {
                if constexpr (std::is_void_v<R>)
                {
                    hook(original, unpackParameter<Parameters>(frame, First[Index])...);
                }
                else
                {
                    setResult<R>(frame, hook(original, unpackParameter<Parameters>(frame, First[Index])...));
                }
            }(std::index_sequence_for<Parameters...>());
        }

        template <typename Hook, typename Signature>
        inline constexpr bool IsTypedHook = false;

        template <typename Hook, TitleResult R, TitleParameter... Parameters>
        inline constexpr bool IsTypedHook<Hook, R(Parameters...)> = std::is_invocable_r_v<R, const Hook&, GOriginal<R(Parameters...)>&, ParameterOf<Parameters>...>;
    }

    // The hooks one owner, the runtime or a mod, places on the game's code through bJIT's
    // hook::Manager, removed when it stops. A hook ends quietly where a call it makes into
    // the title through GFunction or GOriginal does not return. Thread-safe.
    //
    // What is hooked is described by one of the game's functions in namespace black or a
    // GFunction, or else a GSymbol. An address alone is for an instruction within a
    // function, which none of them describes.
    // What a hook's calls keep of the title's state: nothing, as the library bindings. The
    // title's functions take no XMM registers as input, all of those hooked checked from
    // their code; one that does is hooked with bjit::guest::BindingTraits{}, which keeps
    // everything, see bJIT's hook::Manager::HookFunction.
    inline constexpr bjit::guest::BindingTraits TitleTraits{ .KeepXMM = false, .UseHostControl = false, .KeepFlags = false };

    class HookGroup
    {
    public:
        virtual ~HookGroup() = default;

        // As bJIT's hook::Manager's.
        virtual void hookInstruction(bjit::guest::Address address, bjit::hook::InstructionHook hook) = 0;
        virtual void hookFunction(bjit::guest::Address address, bjit::guest::HostFunction function, bjit::guest::CallingConvention convention, std::uint32_t argumentCount, bjit::guest::BindingTraits traits) = 0;
        virtual void hookReturn(bjit::guest::Address address, bjit::guest::HostFunction after, bjit::guest::CallingConvention convention, std::uint32_t argumentCount) = 0;

        // Runs hook(GOriginal<R(Parameters...)>&, arguments...) in place of function, with
        // the function's arguments as their types, those in registers (InRegister) read
        // from them, and returns what it returns as the function's result. Through the
        // GOriginal, hook runs what it replaces. False where function is null.
        template <detail::TitleResult R, detail::TitleParameter... Parameters, typename Hook>
            requires detail::IsTypedHook<Hook, R(Parameters...)>
        bool hookFunction(GFunction<R(Parameters...)> function, Hook hook, bjit::guest::CallingConvention convention, bjit::guest::BindingTraits traits = TitleTraits)
        {
            if (!function)
            {
                return false;
            }
            hookFunction(function.address(), [hook = std::move(hook)](bjit::guest::CallFrame& frame)
            {
                detail::runTypedHook<R, Parameters...>(hook, frame);
            }, convention, GFunction<R(Parameters...)>::ArgumentWords, traits);
            return true;
        }

        // The same, for the function symbol is, as Signature:
        // hookFunction<int(int, float)>(symbol, hook, convention). False where it is data.
        template <typename Signature, typename Hook>
            requires detail::IsTypedHook<Hook, Signature>
        bool hookFunction(const GSymbol& symbol, Hook hook, bjit::guest::CallingConvention convention, bjit::guest::BindingTraits traits = TitleTraits)
        {
            return hookFunction(symbol.function<Signature>(), std::move(hook), convention, traits);
        }

        // As those by address, for the function symbol is. False where it is data.
        bool hookFunction(const GSymbol& symbol, bjit::guest::HostFunction function, bjit::guest::CallingConvention convention, std::uint32_t argumentCount, bjit::guest::BindingTraits traits = TitleTraits)
        {
            if (symbol.kind() != SymbolKind::Function)
            {
                return false;
            }
            hookFunction(symbol.address(), std::move(function), convention, argumentCount, traits);
            return true;
        }

        // As those for a GFunction, for one of the game's functions in namespace black, by
        // its own calling convention. False where it is not located.
        template <detail::ResolvedFunction Function, typename Hook>
            requires detail::IsTypedHook<Hook, typename Function::Signature>
        bool hookFunction(const Function& function, Hook hook, bjit::guest::BindingTraits traits = TitleTraits)
        {
            return hookFunction(function.function(), std::move(hook), function.convention(), traits);
        }

        // As those by address, for one of the game's functions in namespace black, by its own
        // calling convention and arguments. False where it is not located.
        template <detail::ResolvedFunction Function>
        bool hookFunction(const Function& function, bjit::guest::HostFunction hook, bjit::guest::BindingTraits traits = TitleTraits)
        {
            if (!function)
            {
                return false;
            }
            hookFunction(function.address(), std::move(hook), function.convention(), GFunction<typename Function::Signature>::ArgumentWords, traits);
            return true;
        }

        template <detail::ResolvedFunction Function>
        bool hookReturn(const Function& function, bjit::guest::HostFunction after)
        {
            if (!function)
            {
                return false;
            }
            hookReturn(function.address(), std::move(after), function.convention(), GFunction<typename Function::Signature>::ArgumentWords);
            return true;
        }

        bool hookReturn(const GSymbol& symbol, bjit::guest::HostFunction after, bjit::guest::CallingConvention convention, std::uint32_t argumentCount)
        {
            if (symbol.kind() != SymbolKind::Function)
            {
                return false;
            }
            hookReturn(symbol.address(), std::move(after), convention, argumentCount);
            return true;
        }

        // For the instruction at symbol: a function's first, or one a symbol names.
        void hookInstruction(const GSymbol& symbol, bjit::hook::InstructionHook hook)
        {
            hookInstruction(symbol.address(), std::move(hook));
        }
    };
}
