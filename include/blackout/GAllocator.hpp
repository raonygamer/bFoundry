#pragma once

#include <blackout/GFunction.hpp>
#include <blackout/GPointer.hpp>
#include <blackout/Title.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

namespace blackout
{
    // The game's own heap, through its C runtime's malloc, realloc and free, which the
    // runtime names as CRT::malloc, CRT::realloc and CRT::free: for memory the game uses
    // as its own, such as the strings and names its scripts keep. Callable from any thread,
    // as the game's heap takes its own lock. Needs bindTitle.
    class GAllocator
    {
    public:
        // Null where the heap has no room, or the game's C runtime is not named.
        static GPointer<void> allocate(std::uint32_t bytes)
        {
            const auto malloc = function<GPointer<void>(std::uint32_t)>("CRT::malloc");
            return malloc ? malloc(bytes) : nullptr;
        }

        template <typename T>
        static GPointer<T> allocate(std::uint32_t count = 1)
        {
            return allocate(count * static_cast<std::uint32_t>(sizeof(T))).template as<T>();
        }

        template <typename T>
        static GPointer<T> reallocate(GPointer<T> block, std::uint32_t count)
        {
            const auto realloc = function<GPointer<void>(GPointer<void>, std::uint32_t)>("CRT::realloc");
            return realloc ? realloc(block.template as<void>(), count * static_cast<std::uint32_t>(sizeof(T))).template as<T>() : nullptr;
        }

        template <typename T>
        static void free(GPointer<T> block)
        {
            const auto free = function<void(GPointer<void>)>("CRT::free");
            if (block && free)
            {
                free(block.template as<void>());
            }
        }

    private:
        template <typename Signature>
        static GFunction<Signature> function(std::string_view name)
        {
            const SymbolTable* const symbols = detail::s_TitleSymbols;
            const std::optional<bjit::Address> address = symbols ? symbols->function(name) : std::nullopt;
            return GFunction<Signature>(address.value_or(0));
        }
    };
}
