#include <foundry/translation/FloatToInteger.hpp>

#include <libhat/signature.hpp>

namespace foundry::translation
{
    std::uint32_t FloatToInteger::Match(const bjit::translate::RuleContext& context) const
    {
#if defined(__aarch64__)
        const auto& ins = context.GetInstruction();
        const auto& target = ins.Operands[0];
        if (ins.Instruction.mnemonic == ZYDIS_MNEMONIC_CALL && target.type == ZYDIS_OPERAND_TYPE_IMMEDIATE &&
            ins.GetNextAddress() + std::uint32_t(target.imm.value.s) == entry)
        {
            return InlineCall;
        }
#endif
        if (context.GetInstruction().Address != entry || context.GetBlock().size() - context.GetIndex() < Instructions)
        {
            return 0;
        }
        // A later code patch may have invalidated the original site check.
        // Only inspect bytes covered by the decoded instructions.
        const bjit::translate::DecodedInstruction* const last = context.GetAt(Instructions - 1);
        static const auto Signature = hat::parse_signature(Code).value();
        if (last->Instruction.mnemonic != ZYDIS_MNEMONIC_JZ || last->GetNextAddress() - entry != Signature.size())
        {
            return 0;
        }
        const auto* bytes = bjit::guest::ToPointer<const std::byte>(entry);
        for (std::size_t i = 0; i < Signature.size(); ++i)
        {
            if (bytes[i] != Signature[i].value())
            {
                return 0;
            }
        }
        return Instructions;
    }
}
