#include <foundry/translation/FloatToInteger.hpp>

namespace foundry::translation
{
    std::uint32_t FloatToInteger::Match(const bjit::translate::RuleContext& context) const
    {
        if (context.GetInstruction().Address != entry || context.GetBlock().size() - context.GetIndex() < Instructions)
        {
            return 0;
        }
        // The block ends with the JE that the function's first block ends with.
        const bjit::translate::DecodedInstruction* const last = context.GetAt(Instructions - 1);
        return last->Instruction.mnemonic == ZYDIS_MNEMONIC_JZ ? Instructions : 0;
    }
}
