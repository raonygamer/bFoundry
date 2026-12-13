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
    /// Access to the call replaced by a typed title hook.
    ///
    /// @tparam Signature Title function signature including explicit register parameters.
    template <typename Signature>
    class GOriginal;

    /// Calls the preceding hook at this address or the title code if this is the first hook.
    ///
    /// The original shares the replaced call's frame and must stay within this hook invocation.
    ///
    /// @tparam R Result type of the title function.
    /// @tparam Parameters Title parameters with their register assignments.
    template <detail::TitleResult R, detail::TitleParameter... Parameters>
    class GOriginal<R(Parameters...)>
    {
    public:
        /// Borrows the live frame for the duration of a typed hook.
        ///
        /// @param replacedCall Call being intercepted.
        explicit GOriginal(bjit::guest::CallFrame& replacedCall) noexcept :
            frame(replacedCall)
        {
        }

        /// Keeps the frame wrapper local to its invocation.
        GOriginal(const GOriginal&) = delete;
        /// Prevents rebinding to another invocation.
        GOriginal& operator=(const GOriginal&) = delete;

        /// Identifies the function whose call was replaced.
        ///
        /// @return Entry address in the running release.
        bjit::guest::Address GetAddress() const noexcept
        {
            return frame.GetFunction();
        }

        /// Looks up the function through its normal entry point.
        ///
        /// @return Callable that reenters the hook chain, including this hook.
        GFunction<R(Parameters...)> GetFunction() const noexcept
        {
            return GFunction<R(Parameters...)>(GetAddress());
        }

        /// Exposes the replaced call to a hook that needs register access.
        ///
        /// @return Mutable frame borrowed for this invocation.
        bjit::guest::CallFrame& GetFrame() const noexcept
        {
            return frame;
        }

        /// Writes replacement arguments into the frame and invokes the preceding hook or title code.
        ///
        /// @throws TitleCallEnded if the original call does not return.
        /// @param arguments Values to pass in place of the caller's arguments.
        /// @return Decoded result when the signature has a non-void result.
        R operator()(detail::ParameterOf<Parameters>... arguments) const
        {
            [[maybe_unused]] std::uint32_t word = 0;
            [[maybe_unused]] const auto write = [&]<typename Parameter>(detail::ParameterOf<Parameter> argument)
            {
                const std::uint64_t value = detail::PackArgument(argument);
                if constexpr (detail::IsInRegister<Parameter>)
                {
                    frame.GetRegister(Parameter::Register) = static_cast<std::uint32_t>(value);
                    return;
                }
                else
                {
                    WriteWord(word++, static_cast<std::uint32_t>(value));
                    if constexpr (detail::ArgumentWords<detail::ParameterOf<Parameter>> == 2)
                    {
                        WriteWord(word++, static_cast<std::uint32_t>(value >> 32));
                    }
                }
            };
            (write.template operator()<Parameters>(arguments), ...);
            const bjit::guest::CallResult result = frame.CallOriginal();
            if (result.Status != bjit::guest::CallStatus::Returned)
            {
                throw TitleCallEnded();
            }
            if constexpr (!std::is_void_v<R>)
            {
                return detail::UnpackResult<R>(result);
            }
        }

    private:
        /// Stores a word where CallFrame::GetArgument reads it, accounting for fastcall registers.
        ///
        /// @param index Zero-based argument word index.
        /// @param value Bits to write into the argument register or stack slot.
        void WriteWord(std::uint32_t index, std::uint32_t value) const noexcept
        {
            if (frame.GetConvention() == bjit::guest::CallingConvention::Fastcall)
            {
                if (index < 2)
                {
                    frame.GetRegister(index == 0 ? bjit::guest::Register::ECX : bjit::guest::Register::EDX) = value;
                    return;
                }
                index -= 2;
            }
            // Above the return address.
            bjit::guest::Store<std::uint32_t>(frame.GetRegister(bjit::guest::Register::ESP) + 4 + index * 4, value);
        }

        bjit::guest::CallFrame& frame; ///< Live frame borrowed from the current replacement hook.
    };

    namespace detail
    {
        /// Reads a typed argument from its assigned register or one or two argument words.
        ///
        /// @tparam T Parameter including its title calling convention annotation.
        /// @param frame Live title call.
        /// @param word First argument word, ignored for an explicit register parameter.
        /// @return Decoded value with any register annotation removed.
        template <TitleParameter T>
        ParameterOf<T> UnpackParameter(bjit::guest::CallFrame& frame, std::uint32_t word) noexcept
        {
            if constexpr (IsInRegister<T>)
            {
                return UnpackArgument<ParameterOf<T>>(frame.GetRegister(T::Register));
            }
            else
            {
                std::uint64_t value = frame.GetArgument(word);
                if constexpr (ArgumentWords<T> == 2)
                {
                    value |= static_cast<std::uint64_t>(frame.GetArgument(word + 1)) << 32;
                }
                return UnpackArgument<T>(value);
            }
        }

        /// Computes the starting word for each argument in declaration order.
        ///
        /// @tparam Parameters Title signature parameters.
        /// @return Prefix sums of word counts, with explicit register parameters consuming no words.
        template <TitleParameter... Parameters>
        constexpr std::array<std::uint32_t, sizeof...(Parameters)> GetFirstWords() noexcept
        {
            std::array<std::uint32_t, sizeof...(Parameters)> first = {};
            [[maybe_unused]] std::uint32_t word = 0;
            [[maybe_unused]] std::size_t index = 0;
            ((first[index++] = word, word += StackWords<Parameters>), ...);
            return first;
        }

        /// Writes the hook result into EAX and, for 64-bit values, EDX.
        ///
        /// @tparam R Non-void title result type.
        /// @param frame Call receiving the result.
        /// @param result Typed value to encode.
        template <TitleResult R>
        void SetResult(bjit::guest::CallFrame& frame, R result) noexcept
        {
            if constexpr (IsTitleAddress<R>)
            {
                frame.SetResult(result.GetAddress());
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

        /// Decodes arguments and invokes a typed replacement with access to the original call.
        ///
        /// @tparam R Title result type.
        /// @tparam Parameters Title parameters in declaration order.
        /// @tparam Hook Replacement callable type.
        /// @param hook Callback receiving the original and the decoded arguments.
        /// @param frame Live frame into which a non-void result is written.
        template <TitleResult R, TitleParameter... Parameters, typename Hook>
        void RunTypedHook(const Hook& hook, bjit::guest::CallFrame& frame)
        {
            constexpr auto First = GetFirstWords<Parameters...>();
            GOriginal<R(Parameters...)> original(frame);
            [&]<std::size_t... Index>(std::index_sequence<Index...>)
            {
                if constexpr (std::is_void_v<R>)
                {
                    hook(original, UnpackParameter<Parameters>(frame, First[Index])...);
                }
                else
                {
                    SetResult<R>(frame, hook(original, UnpackParameter<Parameters>(frame, First[Index])...));
                }
            }(std::index_sequence_for<Parameters...>());
        }

        /// Tests whether a callable can replace a typed title function.
        ///
        /// @tparam Hook Candidate replacement type.
        /// @tparam Signature Signature of the title function.
        template <typename Hook, typename Signature>
        inline constexpr bool IsTypedHook = false;

        /// Checks invocation with a reference to the original and the unwrapped parameter values.
        ///
        /// @tparam Hook Candidate replacement type.
        /// @tparam R Required result type.
        /// @tparam Parameters Title parameters including their locations.
        template <typename Hook, TitleResult R, TitleParameter... Parameters>
        inline constexpr bool IsTypedHook<Hook, R(Parameters...)> = std::is_invocable_r_v<R, const Hook&, GOriginal<R(Parameters...)>&, ParameterOf<Parameters>...>;
    }

    /// Default binding traits for title hooks, matching the library bindings.
    ///
    /// @note The title functions checked in the game code take no XMM inputs. For a function that does, pass
    ///       `bjit::guest::BindingTraits{}` to preserve the full state as described by
    ///       bjit::hook::Manager::HookFunction.
    inline constexpr bjit::guest::BindingTraits TitleTraits = { .KeepXMM = false, .UseHostControl = false, .KeepFlags = false };

    /// Thread-safe group of bJIT hooks owned by the runtime or by a single mod and removed when it stops.
    ///
    /// Describe functions by their entries in namespace black, a GFunction or a GSymbol. Use an address for an
    /// unnamed instruction inside a function. If a title call through GFunction or GOriginal does not return, the
    /// group catches TitleCallEnded and ends that hook quietly.
    class HookGroup
    {
    public:
        /// Releases the owner's hook registrations through the concrete group.
        virtual ~HookGroup() = default;

        /// Runs a handler before the addressed instruction executes.
        ///
        /// @param address Instruction or function entry address in the running release.
        /// @param hook Handler invoked with the live instruction context.
        virtual void HookInstruction(bjit::guest::Address address, bjit::hook::InstructionHook hook) = 0;
        /// Replaces a title function with a host callback using bJIT's call frame.
        ///
        /// @param address Instruction or function entry address in the running release.
        /// @param function Host replacement operating on the live call frame.
        /// @param convention Calling convention used to construct the frame.
        /// @param argumentCount Number of 32-bit argument words for the bJIT binding.
        /// @param traits State to preserve across the host call.
        virtual void HookFunction(bjit::guest::Address address, bjit::guest::HostFunction function, bjit::guest::CallingConvention convention, std::uint32_t argumentCount, bjit::guest::BindingTraits traits) = 0;
        /// Runs a callback after a normal return, allowing it to change the result.
        ///
        /// @param address Instruction or function entry address in the running release.
        /// @param after Return callback receiving the arguments and result registers.
        /// @param convention Calling convention used to construct the frame.
        /// @param argumentCount Number of 32-bit argument words for the bJIT binding.
        virtual void HookReturn(bjit::guest::Address address, bjit::guest::HostFunction after, bjit::guest::CallingConvention convention, std::uint32_t argumentCount) = 0;

        /// Replaces a title function with a typed callback.
        ///
        /// The callback receives a GOriginal reference followed by the decoded arguments, including those in
        /// explicit registers. It may call the original, and its own return value becomes the title's result.
        ///
        /// @tparam R Result type of the title function.
        /// @tparam Parameters Title parameters including their register annotations.
        /// @tparam Hook Type of the replacement accepting GOriginal and decoded arguments.
        /// @param function Title function to replace or observe.
        /// @param hook Typed replacement retained by the group.
        /// @param convention Calling convention used to construct the frame.
        /// @param traits State to preserve across the host call.
        /// @return False for a null function, true after registration.
        template <detail::TitleResult R, detail::TitleParameter... Parameters, typename Hook>
            requires detail::IsTypedHook<Hook, R(Parameters...)>
        bool HookFunction(GFunction<R(Parameters...)> function, Hook hook, bjit::guest::CallingConvention convention, bjit::guest::BindingTraits traits = TitleTraits)
        {
            if (!function)
            {
                return false;
            }
            HookFunction(function.GetAddress(), [hook = std::move(hook)](bjit::guest::CallFrame& frame)
            {
                detail::RunTypedHook<R, Parameters...>(hook, frame);
            }, convention, GFunction<R(Parameters...)>::ArgumentWords, traits);
            return true;
        }

        /// Applies a typed replacement to a function symbol, as in
        /// `HookFunction<int(int, float)>(symbol, hook, convention)`.
        ///
        /// @tparam Signature Title function signature to use for decoding arguments and encoding the result.
        /// @tparam Hook Type of the replacement accepting GOriginal and decoded arguments.
        /// @param symbol Symbol naming the title code to intercept.
        /// @param hook Typed replacement retained by the group.
        /// @param convention Calling convention used to construct the frame.
        /// @param traits State to preserve across the host call.
        /// @return False for a data symbol, true after registration.
        template <typename Signature, typename Hook>
            requires detail::IsTypedHook<Hook, Signature>
        bool HookFunction(const GSymbol& symbol, Hook hook, bjit::guest::CallingConvention convention, bjit::guest::BindingTraits traits = TitleTraits)
        {
            return HookFunction(symbol.GetFunction<Signature>(), std::move(hook), convention, traits);
        }

        /// Replaces the function named by a symbol using an untyped call frame.
        ///
        /// @param symbol Symbol naming the title code to intercept.
        /// @param function Host replacement operating on the live call frame.
        /// @param convention Calling convention used to construct the frame.
        /// @param argumentCount Number of 32-bit argument words for the bJIT binding.
        /// @param traits State to preserve across the host call.
        /// @return False for a data symbol, true after registration.
        bool HookFunction(const GSymbol& symbol, bjit::guest::HostFunction function, bjit::guest::CallingConvention convention, std::uint32_t argumentCount, bjit::guest::BindingTraits traits = TitleTraits)
        {
            if (symbol.GetKind() != SymbolKind::Function)
            {
                return false;
            }
            HookFunction(symbol.GetAddress(), std::move(function), convention, argumentCount, traits);
            return true;
        }

        /// Installs a typed hook using a function and its recorded calling convention from namespace black.
        ///
        /// @tparam Function Resolved title function type.
        /// @tparam Hook Type of the replacement accepting GOriginal and decoded arguments.
        /// @param function Title function to replace or observe.
        /// @param hook Typed replacement retained by the group.
        /// @param traits State to preserve across the host call.
        /// @return False if the function is unresolved, true after registration.
        template <detail::ResolvedFunction Function, typename Hook>
            requires detail::IsTypedHook<Hook, typename Function::Signature>
        bool HookFunction(const Function& function, Hook hook, bjit::guest::BindingTraits traits = TitleTraits)
        {
            return HookFunction(function.GetFunction(), std::move(hook), function.GetConvention(), traits);
        }

        /// Installs a frame callback using the recorded convention and argument count.
        ///
        /// @tparam Function Resolved title function type.
        /// @param function Title function to replace or observe.
        /// @param hook Host replacement operating on the live call frame.
        /// @param traits State to preserve across the host call.
        /// @return False if the function is unresolved, true after registration.
        template <detail::ResolvedFunction Function>
        bool HookFunction(const Function& function, bjit::guest::HostFunction hook, bjit::guest::BindingTraits traits = TitleTraits)
        {
            if (!function)
            {
                return false;
            }
            HookFunction(function.GetAddress(), std::move(hook), function.GetConvention(), GFunction<typename Function::Signature>::ArgumentWords, traits);
            return true;
        }

        /// Observes normal returns from a resolved title function.
        ///
        /// @tparam Function Resolved title function type.
        /// @param function Title function to replace or observe.
        /// @param after Return callback receiving the arguments and result registers.
        /// @return False if the function is unresolved, true after registration.
        template <detail::ResolvedFunction Function>
        bool HookReturn(const Function& function, bjit::guest::HostFunction after)
        {
            if (!function)
            {
                return false;
            }
            HookReturn(function.GetAddress(), std::move(after), function.GetConvention(), GFunction<typename Function::Signature>::ArgumentWords);
            return true;
        }

        /// Observes normal returns from the function named by a symbol.
        ///
        /// @param symbol Symbol naming the title code to intercept.
        /// @param after Return callback receiving the arguments and result registers.
        /// @param convention Calling convention used to construct the frame.
        /// @param argumentCount Number of 32-bit argument words for the bJIT binding.
        /// @return False for a data symbol, true after registration.
        bool HookReturn(const GSymbol& symbol, bjit::guest::HostFunction after, bjit::guest::CallingConvention convention, std::uint32_t argumentCount)
        {
            if (symbol.GetKind() != SymbolKind::Function)
            {
                return false;
            }
            HookReturn(symbol.GetAddress(), std::move(after), convention, argumentCount);
            return true;
        }

        /// Runs a handler before the instruction named by a symbol, including a function's first instruction.
        ///
        /// @param symbol Symbol naming the title code to intercept.
        /// @param hook Handler invoked with the live instruction context.
        void HookInstruction(const GSymbol& symbol, bjit::hook::InstructionHook hook)
        {
            HookInstruction(symbol.GetAddress(), std::move(hook));
        }
    };
}
