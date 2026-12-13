#pragma once

#include <bjit/guest/Machine.hpp>

#include <stdexcept>

/// Gives a class defined in a header one type identity across the runtime's and the mods'
/// libraries, so that what one throws, another catches. Empty on Windows.
#if defined(_WIN32)
#define FOUNDRY_VISIBLE
#else
#define FOUNDRY_VISIBLE __attribute__((visibility("default")))
#endif

namespace foundry
{
    /// Thrown by a call into the title that did not return: the title unwound past it, or its
    /// thread stopped.
    ///
    /// A hook that makes the call then returns at once; HookGroup's hooks catch it.
    class FOUNDRY_VISIBLE TitleCallEnded : public std::runtime_error
    {
    public:
        /// Makes the error, with a message that says the call did not return.
        TitleCallEnded() :
            std::runtime_error("a call into the title did not return")
        {
        }
    };

    /// The runtime's internals that its headers share with the mods' code, which mods do not
    /// use themselves.
    namespace detail
    {
        /// The machine this library's calls into the title run on, or null before it is bound:
        /// each module has its own, which it binds as it starts.
        inline bjit::guest::Machine* TitleMachine = nullptr;

        /// Binds this library's calls into the title to the runner's machine: a mod's through
        /// Mod::Initialize, the runtime's for itself.
        ///
        /// @param machine The runner's machine, which outlives the library.
        inline void Initialize(bjit::guest::Machine& machine) noexcept
        {
            TitleMachine = &machine;
        }
    }
}
