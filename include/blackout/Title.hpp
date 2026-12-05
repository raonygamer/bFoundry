#pragma once

#include <blackout/Symbols.hpp>

#include <bjit/Recompiler.hpp>

#include <stdexcept>

#if defined(_WIN32)
#define BLACKOUT_VISIBLE
#else
#define BLACKOUT_VISIBLE __attribute__((visibility("default")))
#endif

namespace blackout
{
    // Thrown by a call into the title that did not return: the title unwound past it, or its
    // thread stopped. A hook that makes the call then returns at once; HookGroup's hooks
    // catch it.
    class BLACKOUT_VISIBLE TitleCallEnded : public std::runtime_error
    {
    public:
        TitleCallEnded() :
            std::runtime_error("a call into the title did not return")
        {
        }
    };

    namespace detail
    {
        // This library's binding: each module has its own, which it makes as it starts.
        inline bjit::Recompiler* s_TitleRecompiler = nullptr;
        inline const SymbolTable* s_TitleSymbols = nullptr;
    }

    // Binds this library's GFunction and GAllocator to the runner's recompiler and the
    // game's symbols, which outlive it: a mod binds as it starts, the runtime for itself.
    inline void bindTitle(bjit::Recompiler& recompiler, const SymbolTable& symbols) noexcept
    {
        detail::s_TitleRecompiler = &recompiler;
        detail::s_TitleSymbols = &symbols;
    }
}
