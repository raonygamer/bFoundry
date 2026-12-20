#include <foundry/translation/SineCosine.hpp>

namespace foundry::translation
{
    namespace
    {
        /// Tests a candidate address component.
        ///
        /// @param reg Decoded base or index.
        /// @return True for an absent register or a 32-bit general register.
        bool IsGeneralOrNone(ZydisRegister reg) noexcept
        {
            return reg == ZYDIS_REGISTER_NONE || (reg >= ZYDIS_REGISTER_EAX && reg <= ZYDIS_REGISTER_EDI);
        }

        /// Checks for a flat 32-bit memory operand.
        ///
        /// @param operand Candidate load or store operand.
        /// @return True for a supported DS or SS reference.
        bool IsFloat(const ZydisDecodedOperand& operand) noexcept
        {
            const ZydisRegister segment = operand.mem.segment;
            return operand.type == ZYDIS_OPERAND_TYPE_MEMORY && operand.mem.type == ZYDIS_MEMOP_TYPE_MEM && operand.size == 32 && (segment == ZYDIS_REGISTER_DS || segment == ZYDIS_REGISTER_SS) && IsGeneralOrNone(operand.mem.base) && IsGeneralOrNone(operand.mem.index);
        }

        /// Compares the full addressing expressions of two loads.
        ///
        /// @param a Input to the sine.
        /// @param b Input to the cosine.
        /// @return True if both loads use the same segment, registers, scale and displacement.
        bool SameAddress(const ZydisDecodedOperand& a, const ZydisDecodedOperand& b) noexcept
        {
            return a.mem.segment == b.mem.segment && a.mem.base == b.mem.base && a.mem.index == b.mem.index && a.mem.scale == b.mem.scale && a.mem.disp.value == b.mem.disp.value;
        }

        /// Checks separation of two four-byte accesses.
        ///
        /// @param a Sine destination.
        /// @param b Input needed again for the cosine.
        /// @return True only with identical addressing terms and displacements at least four bytes apart.
        bool Apart(const ZydisDecodedOperand& a, const ZydisDecodedOperand& b) noexcept
        {
            if (a.mem.segment != b.mem.segment || a.mem.base != b.mem.base || a.mem.index != b.mem.index || a.mem.scale != b.mem.scale)
            {
                return false;
            }
            const std::int64_t distance = a.mem.disp.value - b.mem.disp.value;
            return distance >= 4 || distance <= -4;
        }

        /// Checks one instruction of the candidate sequence.
        ///
        /// @param context Block and starting instruction.
        /// @param offset Instruction index relative to the start.
        /// @param mnemonic Required operation.
        /// @param memory Whether one explicit float operand is required instead of none.
        /// @return Borrowed instruction or null for a missing instruction, wrong mnemonic or unsupported
        ///         operands.
        const bjit::translate::DecodedInstruction* Step(const bjit::translate::RuleContext& context, std::uint32_t offset, ZydisMnemonic mnemonic, bool memory)
        {
            const bjit::translate::DecodedInstruction* const decoded = context.GetAt(offset);
            if (!decoded || decoded->Instruction.mnemonic != mnemonic || decoded->Instruction.operand_count_visible != (memory ? 1 : 0))
            {
                return nullptr;
            }
            if (memory && !IsFloat(decoded->Operands[0]))
            {
                return nullptr;
            }
            return decoded;
        }
    }

    std::uint32_t SineCosine::Match(const bjit::translate::RuleContext& context) const
    {
        const bjit::translate::DecodedInstruction* const loadSine = Step(context, 0, ZYDIS_MNEMONIC_FLD, true);
        const bjit::translate::DecodedInstruction* const sine = Step(context, 1, ZYDIS_MNEMONIC_FSIN, false);
        const bjit::translate::DecodedInstruction* const storeSine = Step(context, 2, ZYDIS_MNEMONIC_FSTP, true);
        const bjit::translate::DecodedInstruction* const loadCosine = Step(context, 3, ZYDIS_MNEMONIC_FLD, true);
        const bjit::translate::DecodedInstruction* const cosine = Step(context, 4, ZYDIS_MNEMONIC_FCOS, false);
        const bjit::translate::DecodedInstruction* const storeCosine = Step(context, 5, ZYDIS_MNEMONIC_FSTP, true);
        if (!loadSine || !sine || !storeSine || !loadCosine || !cosine || !storeCosine)
        {
            return 0;
        }
        const ZydisDecodedOperand& x = loadSine->Operands[0];
        // Both of x, which the sine's store leaves alone.
        if (!SameAddress(x, loadCosine->Operands[0]) || !Apart(storeSine->Operands[0], x))
        {
            return 0;
        }
        return 6;
    }
}
