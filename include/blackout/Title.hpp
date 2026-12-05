#pragma once

#include <bjit/Recompiler.hpp>

#include <stdexcept>

#if defined(_WIN32)
#define BLACKOUT_VISIBLE
#else
#define BLACKOUT_VISIBLE __attribute__((visibility("default")))
#endif

namespace blackout
{
    class GSymbolTable;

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
        inline const GSymbolTable* s_TitleSymbols = nullptr;

        // Sets up this library's binding on the runner's recompiler and the game's symbols,
        // which outlive it: a mod's through Mod::initialize, the runtime's for itself.
        inline void initialize(bjit::Recompiler& recompiler, const GSymbolTable& symbols) noexcept
        {
            s_TitleRecompiler = &recompiler;
            s_TitleSymbols = &symbols;
        }
    }
}
