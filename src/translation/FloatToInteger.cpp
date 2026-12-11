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
        x86::Assembler& a = emitter.assembler();
        // ST(0), in XMM8, truncated as FISTTP does: out of range, the integer indefinite.
        a.cvttsd2si(x86::r14, x86::xmm8);
        a.mov(x86::eax, x86::r14d);
        a.shr(x86::r14, 32);
        a.mov(x86::edx, x86::r14d);
        emitter.popX87(1);
        // As LEAVE and RET leave it: ESP and EBP as they came in. Its callers, being
        // compiled C, read neither the flags it leaves nor ECX, which it no longer changes.
        emitter.returnFromFunction(0);
        return true;
    }

    bool FloatToInteger::translateIR(bjit::IREmitter& emitter, std::uint32_t) const
    {
        using bjit::IRType;
        const bjit::IRValue integer = emitter.convert(bjit::IRConversion::FloatToInteger, IRType::I64, emitter.readX87(0));
        emitter.popX87(1);
        const bjit::IRValue high = emitter.binary(bjit::IROperation::ShiftRight, integer, emitter.constant(IRType::I64, 32));
        emitter.writeRegister(ZYDIS_REGISTER_EAX, emitter.convert(bjit::IRConversion::Truncate, IRType::I32, integer));
        emitter.writeRegister(ZYDIS_REGISTER_EDX, emitter.convert(bjit::IRConversion::Truncate, IRType::I32, high));
        emitter.returnFromFunction(0);
        return true;
    }
}
