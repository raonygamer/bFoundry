#include <foundry/translation/FloatToInteger.hpp>

namespace foundry::translation
{
    bool FloatToInteger::Translate(bjit::translate::RuleEmitter& emitter, std::uint32_t) const
    {
        using namespace asmjit;
        if (!CpuInfo::host().features().x86().has_sse3())
        {
            return false;
        }
        x86::Assembler& a = emitter.GetAssembler();
        // Below the return address, where the function's own frame went.
        const x86::Mem integer = x86::qword_ptr(x86::r9, -8);
        a.fisttp(integer);
        a.mov(x86::eax, x86::dword_ptr(x86::r9, -8));
        a.mov(x86::edx, x86::dword_ptr(x86::r9, -4));
        // As LEAVE and RET leave it: ESP and EBP as they came in. Its callers, being
        // compiled C, read neither the flags it leaves nor ECX, which it no longer changes.
        emitter.ReturnFromFunction(0);
        return true;
    }
}
