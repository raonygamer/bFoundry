#pragma once

#include <blackout/GFunction.hpp>
#include <blackout/GSymbol.hpp>
#include <blackout/Title.hpp>
#include <blackout/game/GameFunction.hpp>

#include <bjit/HookManager.hpp>
#include <bjit/HostCall.hpp>

#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace blackout
{
    template <typename Signature>
    class GOriginal;

    // What a typed function hook runs in place of: the hook placed before it at the
    // function, or else the game's own code. Handed to the hook with the function's
    // address and the frame of the call it replaces.
    template <detail::TitleResult R, detail::TitleArgument... Arguments>
    class GOriginal<R(Arguments...)>
    {
    public:
        explicit GOriginal(bjit::CallFrame& frame) noexcept :
            m_Frame(frame)
        {
        }

        GOriginal(const GOriginal&) = delete;
        GOriginal& operator=(const GOriginal&) = delete;

        // The hooked function's address.
        bjit::Address address() const noexcept
        {
            return m_Frame.function();
        }

        // The hooked function, which calling runs the hooks again.
        GFunction<R(Arguments...)> function() const noexcept
        {
            return GFunction<R(Arguments...)>(address());
        }

        bjit::CallFrame& frame() const noexcept
        {
            return m_Frame;
        }

        // Runs it with arguments, which take the place of the caller's, and returns its
        // result. Throws TitleCallEnded where it does not return.
        R operator()(Arguments... arguments) const
        {
            [[maybe_unused]] std::uint32_t word = 0;
            [[maybe_unused]] const auto write = [&]<typename T>(T argument)
            {
                const std::uint64_t value = detail::packArgument(argument);
                writeWord(word++, static_cast<std::uint32_t>(value));
                if constexpr (detail::ArgumentWords<T> == 2)
                {
                    writeWord(word++, static_cast<std::uint32_t>(value >> 32));
                }
            };
            (write(arguments), ...);
            const bjit::TitleCallResult result = m_Frame.callOriginal();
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
        // Puts an argument's word where CallFrame::argument reads it.
        void writeWord(std::uint32_t index, std::uint32_t value) const noexcept
        {
            if (m_Frame.convention() == bjit::CallingConvention::Fastcall)
            {
                if (index < 2)
                {
                    m_Frame.registerValue(index == 0 ? bjit::Register::ECX : bjit::Register::EDX) = value;
                    return;
                }
                index -= 2;
            }
            // Above the return address.
            bjit::store<std::uint32_t>(m_Frame.registerValue(bjit::Register::ESP) + 4 + index * 4, value);
        }

        bjit::CallFrame& m_Frame;
    };

    namespace detail
    {
        template <TitleArgument T>
        T unpackArgument(const bjit::CallFrame& frame, std::uint32_t word) noexcept
        {
            std::uint64_t value = frame.argument(word);
            if constexpr (ArgumentWords<T> == 2)
            {
                value |= static_cast<std::uint64_t>(frame.argument(word + 1)) << 32;
            }
            if constexpr (IsTitleAddress<T>)
            {
                return T(static_cast<bjit::Address>(value));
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

        // The first 32-bit word of each argument.
        template <TitleArgument... Arguments>
        constexpr std::array<std::uint32_t, sizeof...(Arguments)> firstWords() noexcept
        {
            std::array<std::uint32_t, sizeof...(Arguments)> first = {};
            [[maybe_unused]] std::uint32_t word = 0;
            [[maybe_unused]] std::size_t index = 0;
            ((first[index++] = word, word += ArgumentWords<Arguments>), ...);
            return first;
        }

        template <TitleResult R>
        void setResult(bjit::CallFrame& frame, R result) noexcept
        {
            if constexpr (IsTitleAddress<R>)
            {
                frame.returns(result.address());
            }
            else if constexpr (sizeof(R) == 8)
            {
                frame.returns64(static_cast<std::uint64_t>(result));
            }
            else
            {
                frame.returns(static_cast<std::uint32_t>(result));
            }
        }

        // Runs a typed function hook on the frame of the call it replaces.
        template <TitleResult R, TitleArgument... Arguments, typename Hook>
        void runTypedHook(const Hook& hook, bjit::CallFrame& frame)
        {
            constexpr auto First = firstWords<Arguments...>();
            GOriginal<R(Arguments...)> original(frame);
            [&]<std::size_t... Index>(std::index_sequence<Index...>)
            {
                if constexpr (std::is_void_v<R>)
                {
                    hook(original, unpackArgument<Arguments>(frame, First[Index])...);
                }
                else
                {
                    setResult<R>(frame, hook(original, unpackArgument<Arguments>(frame, First[Index])...));
                }
            }(std::index_sequence_for<Arguments...>());
        }

        template <typename Hook, typename Signature>
        inline constexpr bool IsTypedHook = false;

        template <typename Hook, TitleResult R, TitleArgument... Arguments>
        inline constexpr bool IsTypedHook<Hook, R(Arguments...)> = std::is_invocable_r_v<R, const Hook&, GOriginal<R(Arguments...)>&, Arguments...>;
    }

    // The hooks one owner, the runtime or a mod, places on the game's code through bJIT's
    // HookManager, removed when it stops. A hook ends quietly where a call it makes into
    // the title through GFunction or GOriginal does not return. Thread-safe.
    //
    // What is hooked is described by one of the game's functions in namespace black or a
    // GFunction, or else a GSymbol. An address alone is for an instruction within a
    // function, which none of them describes.
    class HookGroup
    {
    public:
        virtual ~HookGroup() = default;

        // As bJIT's HookManager's.
        virtual void hookInstruction(bjit::Address address, bjit::InstructionHook hook) = 0;
        virtual void hookFunction(bjit::Address address, bjit::HostFunction function, bjit::CallingConvention convention, std::uint32_t argumentCount) = 0;
        virtual void hookReturn(bjit::Address address, bjit::HostFunction after, bjit::CallingConvention convention, std::uint32_t argumentCount) = 0;

        // Runs hook(GOriginal<R(Arguments...)>&, Arguments...) in place of function, with
        // the function's arguments as their types, and returns what it returns as the
        // function's result. Through the GOriginal, hook runs what it replaces. False
        // where function is null.
        template <detail::TitleResult R, detail::TitleArgument... Arguments, typename Hook>
            requires detail::IsTypedHook<Hook, R(Arguments...)>
        bool hookFunction(GFunction<R(Arguments...)> function, Hook hook, bjit::CallingConvention convention)
        {
            if (!function)
            {
                return false;
            }
            constexpr std::uint32_t Words = (std::uint32_t{ 0 } + ... + detail::ArgumentWords<Arguments>);
            hookFunction(function.address(), [hook = std::move(hook)](bjit::CallFrame& frame)
            {
                detail::runTypedHook<R, Arguments...>(hook, frame);
            }, convention, Words);
            return true;
        }

        // The same, for the function symbol is, as Signature:
        // hookFunction<int(int, float)>(symbol, hook, convention). False where it is data.
        template <typename Signature, typename Hook>
            requires detail::IsTypedHook<Hook, Signature>
        bool hookFunction(const GSymbol& symbol, Hook hook, bjit::CallingConvention convention)
        {
            return hookFunction(symbol.function<Signature>(), std::move(hook), convention);
        }

        // As those by address, for the function symbol is. False where it is data.
        bool hookFunction(const GSymbol& symbol, bjit::HostFunction function, bjit::CallingConvention convention, std::uint32_t argumentCount)
        {
            if (symbol.kind() != SymbolKind::Function)
            {
                return false;
            }
            hookFunction(symbol.address(), std::move(function), convention, argumentCount);
            return true;
        }

        // As those for a GFunction, for one of the game's functions in namespace black, by
        // its own calling convention. False where it is not located.
        template <typename Signature, bjit::CallingConvention Convention, typename Hook>
            requires detail::IsTypedHook<Hook, Signature>
        bool hookFunction(const game::GameFunction<Signature, Convention>& function, Hook hook)
        {
            return hookFunction(function.function(), std::move(hook), Convention);
        }

        // As those by address, for one of the game's functions in namespace black, by its own
        // calling convention and arguments. False where it is not located.
        template <typename Signature, bjit::CallingConvention Convention>
        bool hookFunction(const game::GameFunction<Signature, Convention>& function, bjit::HostFunction hook)
        {
            if (!function)
            {
                return false;
            }
            hookFunction(function.address(), std::move(hook), Convention, game::GameFunction<Signature, Convention>::ArgumentWords);
            return true;
        }

        template <typename Signature, bjit::CallingConvention Convention>
        bool hookReturn(const game::GameFunction<Signature, Convention>& function, bjit::HostFunction after)
        {
            if (!function)
            {
                return false;
            }
            hookReturn(function.address(), std::move(after), Convention, game::GameFunction<Signature, Convention>::ArgumentWords);
            return true;
        }

        bool hookReturn(const GSymbol& symbol, bjit::HostFunction after, bjit::CallingConvention convention, std::uint32_t argumentCount)
        {
            if (symbol.kind() != SymbolKind::Function)
            {
                return false;
            }
            hookReturn(symbol.address(), std::move(after), convention, argumentCount);
            return true;
        }

        // For the instruction at symbol: a function's first, or one a symbol names.
        void hookInstruction(const GSymbol& symbol, bjit::InstructionHook hook)
        {
            hookInstruction(symbol.address(), std::move(hook));
        }
    };
}
