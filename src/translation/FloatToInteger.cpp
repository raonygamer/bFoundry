#include <foundry/translation/FloatToInteger.hpp>

namespace foundry::translation
{
    std::uint32_t FloatToInteger::match(const bjit::TranslationContext& context) const
    {
        if (context.instruction().Address != m_Entry || context.block().size() - context.index() < Instructions)
        {
            return 0;
        }
        // The block ends with the JE that the function's first block ends with.
        const bjit::DecodedInstruction* const last = context.at(Instructions - 1);
        return last->Instruction.mnemonic == ZYDIS_MNEMONIC_JZ ? Instructions : 0;
    }

    bool FloatToInteger::translate(bjit::TranslationEmitter& emitter, std::uint32_t) const
    {
        using namespace asmjit;
        if (!CpuInfo::host().features().x86().has_sse3())
        {
            return false;
        }
        x86::Assembler* const assembler = emitter.assemblerOf<x86::Assembler>();
        if (assembler == nullptr)
        {
            return false;
        }
        x86::Assembler& a = *assembler;
        // Below the return address, where the function's own frame went.
        const x86::Mem integer = x86::qword_ptr(x86::r9, -8);
        a.fisttp(integer);
        a.mov(x86::eax, x86::dword_ptr(x86::r9, -8));
        a.mov(x86::edx, x86::dword_ptr(x86::r9, -4));
        // As LEAVE and RET leave it: ESP and EBP as they came in. Its callers, being
        // compiled C, read neither the flags it leaves nor ECX, which it no longer changes.
        emitter.returnFromFunction(0);
        return true;
    }
}
