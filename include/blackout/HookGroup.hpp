#pragma once

#include <bjit/HookManager.hpp>
#include <bjit/HostCall.hpp>

#include <cstdint>

namespace blackout
{
    // The hooks one owner, the runtime or a mod, places on the game's code through bJIT's
    // HookManager, removed when it stops. A hook ends quietly where a call it makes into
    // the title through GFunction does not return. Thread-safe.
    class HookGroup
    {
    public:
        virtual ~HookGroup() = default;

        // As bJIT's HookManager's.
        virtual void hookInstruction(bjit::Address address, bjit::InstructionHook hook) = 0;
        virtual void hookFunction(bjit::Address address, bjit::HostFunction function, bjit::CallingConvention convention, std::uint32_t argumentCount) = 0;
        virtual void hookReturn(bjit::Address address, bjit::HostFunction after, bjit::CallingConvention convention, std::uint32_t argumentCount) = 0;
    };
}
