#pragma once

#include <bjit/guest/Machine.hpp>

#include <stdexcept>

#if defined(_WIN32)
#define FOUNDRY_VISIBLE
#else
#define FOUNDRY_VISIBLE __attribute__((visibility("default")))
#endif

namespace foundry
{
    // Thrown by a call into the title that did not return: the title unwound past it, or its
    // thread stopped. A hook that makes the call then returns at once; HookGroup's hooks
    // catch it.
    class FOUNDRY_VISIBLE TitleCallEnded : public std::runtime_error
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
        inline bjit::guest::Machine* s_TitleRecompiler = nullptr;

        // Sets up this library's binding on the runner's recompiler, which outlives it: a
        // mod's through Mod::initialize, the runtime's for itself.
        inline void initialize(bjit::guest::Machine& recompiler) noexcept
        {
            s_TitleRecompiler = &recompiler;
        }
    }
}
