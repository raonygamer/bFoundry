#include <foundry/translation/SineCosine.hpp>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace foundry::translation
{
    namespace
    {
        using namespace asmjit;

        // The doubles the code reads, by their index in Constants.
        enum Constant : std::uint32_t
        {
            // |x|: the sign bit cleared, in the low lane.
            AbsoluteMask,
            AbsoluteMaskHigh,
            // Past it, the x87 instructions run.
            Limit,
            TwoOverPi,
            // 1.5 × 2⁵²: added, it rounds to an integer, which its low bits then are.
            RoundingMagic,
            // π/2 in three parts, fdlibm's, so that k × each is exact for k below 2²⁰.
            HalfPi1,
            HalfPi2,
            HalfPi3,
            // fdlibm's __kernel_sin, on |r| ≤ π/4: r + r³(S1 + r²(S2 + … + r²S6)).
            S1,
            S2,
            S3,
            S4,
            S5,
            S6,
            // fdlibm's __kernel_cos: 1 - r²/2 + r⁴(C1 + r²(C2 + … + r²C6)).
            C1,
            C2,
            C3,
            C4,
            C5,
            C6,
            Half,
            One,
            ConstantCount
        };

        constexpr std::array<double, ConstantCount> Constants = {
            std::bit_cast<double>(std::uint64_t{ 0x7FFFFFFFFFFFFFFF }),
            std::bit_cast<double>(std::uint64_t{ 0 }),
            1.0e6,
            6.36619772367581382433e-01,
            6755399441055744.0,
            1.57079632673412561417e+00,
            6.07710050630396597660e-11,
            2.02226624871116645580e-21,
            -1.66666666666666324348e-01,
            8.33333333332248946124e-03,
            -1.98412698298579493134e-04,
            2.75573137070700676789e-06,
            -2.50507602534068634195e-08,
            1.58969099521155010221e-10,
            4.16666666666666019037e-02,
            -1.38888888888741095749e-03,
            2.48015872894767294178e-05,
            -2.75573143513906633035e-07,
            2.08757232129817482790e-09,
            -1.13596475577881948265e-11,
            0.5,
            1.0,
        };

        bool IsGeneralOrNone(ZydisRegister reg) noexcept
        {
            return reg == ZYDIS_REGISTER_NONE || (reg >= ZYDIS_REGISTER_EAX && reg <= ZYDIS_REGISTER_EDI);
        }

        // A 32-bit float in memory, through the flat segments, as the emitter reaches it.
        bool IsFloat(const ZydisDecodedOperand& operand) noexcept
        {
            const ZydisRegister segment = operand.mem.segment;
            return operand.type == ZYDIS_OPERAND_TYPE_MEMORY && operand.mem.type == ZYDIS_MEMOP_TYPE_MEM && operand.size == 32 && (segment == ZYDIS_REGISTER_DS || segment == ZYDIS_REGISTER_SS) && IsGeneralOrNone(operand.mem.base) && IsGeneralOrNone(operand.mem.index);
        }

        bool SameAddress(const ZydisDecodedOperand& a, const ZydisDecodedOperand& b) noexcept
        {
            return a.mem.segment == b.mem.segment && a.mem.base == b.mem.base && a.mem.index == b.mem.index && a.mem.scale == b.mem.scale && a.mem.disp.value == b.mem.disp.value;
        }

        // Whether a 4-byte store to a cannot reach the 4 bytes at b: both off the same
        // registers, apart.
        bool Apart(const ZydisDecodedOperand& a, const ZydisDecodedOperand& b) noexcept
        {
            if (a.mem.segment != b.mem.segment || a.mem.base != b.mem.base || a.mem.index != b.mem.index || a.mem.scale != b.mem.scale)
            {
                return false;
            }
            const std::int64_t distance = a.mem.disp.value - b.mem.disp.value;
            return distance >= 4 || distance <= -4;
        }

        // The instruction offset on from the context's, if it is mnemonic with operands of
        // its own (an explicit memory one, or none).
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

        x86::Mem At(const x86::Mem& constants, Constant index)
        {
            x86::Mem field = constants;
            field.add_offset(static_cast<std::int64_t>(index) * 8);
            return field;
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

    bool SineCosine::Translate(bjit::translate::RuleEmitter& emitter, std::uint32_t count) const
    {
        x86::Assembler& a = emitter.GetAssembler();
        const ZydisDecodedOperand& x = emitter.GetAt(0)->Operands[0];
        const ZydisDecodedOperand& sine = emitter.GetAt(2)->Operands[0];
        const ZydisDecodedOperand& cosine = emitter.GetAt(5)->Operands[0];
        const x86::Mem constants = emitter.AddConstant(std::as_bytes(std::span(Constants)), 16);
        const bool keepFlags = emitter.AreFlagsLiveAfter(count);
        Label fallback = a.new_label();
        Label done = a.new_label();

        if (keepFlags)
        {
            a.pushfq();
        }
        // XMM8 = x, if |x| is below the limit.
        const std::optional<x86::Mem> input = emitter.GetMemory(x);
        if (!input)
        {
            a.jmp(fallback);
        }
        else
        {
            a.cvtss2sd(x86::xmm8, *input);
        }
        a.movapd(x86::xmm9, x86::xmm8);
        a.andpd(x86::xmm9, At(constants, AbsoluteMask));
        a.ucomisd(x86::xmm9, At(constants, Limit));
        a.jae(fallback);
        a.jp(fallback);

        // k = x × 2/π rounded, as R14's low bits and in XMM9; r = x - k × π/2 in XMM8.
        a.movapd(x86::xmm9, x86::xmm8);
        a.mulsd(x86::xmm9, At(constants, TwoOverPi));
        a.addsd(x86::xmm9, At(constants, RoundingMagic));
        a.movq(x86::r14, x86::xmm9);
        a.subsd(x86::xmm9, At(constants, RoundingMagic));
        for (const Constant part : { HalfPi1, HalfPi2, HalfPi3 })
        {
            a.movapd(x86::xmm10, x86::xmm9);
            a.mulsd(x86::xmm10, At(constants, part));
            a.subsd(x86::xmm8, x86::xmm10);
        }
        // z = r² in XMM9.
        a.movapd(x86::xmm9, x86::xmm8);
        a.mulsd(x86::xmm9, x86::xmm9);
        // sin r in XMM10.
        a.movsd(x86::xmm10, At(constants, S6));
        for (const Constant term : { S5, S4, S3, S2, S1 })
        {
            a.mulsd(x86::xmm10, x86::xmm9);
            a.addsd(x86::xmm10, At(constants, term));
        }
        a.mulsd(x86::xmm10, x86::xmm9);
        a.mulsd(x86::xmm10, x86::xmm8);
        a.addsd(x86::xmm10, x86::xmm8);
        // cos r in XMM12.
        a.movsd(x86::xmm11, At(constants, C6));
        for (const Constant term : { C5, C4, C3, C2, C1 })
        {
            a.mulsd(x86::xmm11, x86::xmm9);
            a.addsd(x86::xmm11, At(constants, term));
        }
        a.mulsd(x86::xmm11, x86::xmm9);
        a.mulsd(x86::xmm11, x86::xmm9);
        a.movapd(x86::xmm8, x86::xmm9);
        a.mulsd(x86::xmm8, At(constants, Half));
        a.movsd(x86::xmm12, At(constants, One));
        a.subsd(x86::xmm12, x86::xmm8);
        a.addsd(x86::xmm12, x86::xmm11);

        // By the quadrant, k mod 4: sin x is sin r, cos r, -sin r or -cos r, and cos x is
        // cos r, -sin r, -cos r or sin r. Odd quadrants swap them, through a mask in XMM13.
        a.mov(x86::r11d, x86::r14d);
        a.and_(x86::r11d, 1);
        a.neg(x86::r11);
        a.movq(x86::xmm13, x86::r11);
        a.movapd(x86::xmm14, x86::xmm13);
        a.andnpd(x86::xmm14, x86::xmm10);
        a.movapd(x86::xmm15, x86::xmm13);
        a.andpd(x86::xmm15, x86::xmm12);
        a.orpd(x86::xmm14, x86::xmm15);
        a.movapd(x86::xmm15, x86::xmm13);
        a.andnpd(x86::xmm15, x86::xmm12);
        a.andpd(x86::xmm13, x86::xmm10);
        a.orpd(x86::xmm13, x86::xmm15);
        // The sine is negative in quadrants 2 and 3, the cosine in 1 and 2.
        a.mov(x86::r11d, x86::r14d);
        a.and_(x86::r11d, 2);
        a.shl(x86::r11, 62);
        a.movq(x86::xmm15, x86::r11);
        a.xorpd(x86::xmm14, x86::xmm15);
        a.lea(x86::r11d, x86::ptr(x86::r14, 1));
        a.and_(x86::r11d, 2);
        a.shl(x86::r11, 62);
        a.movq(x86::xmm15, x86::r11);
        a.xorpd(x86::xmm13, x86::xmm15);

        // Stored as floats, as FSTP rounds them.
        const auto store = [&](const ZydisDecodedOperand& operand, x86::Vec value)
        {
            a.cvtsd2ss(value, value);
            if (const std::optional<x86::Mem> target = emitter.GetMemory(operand))
            {
                a.movss(*target, value);
                emitter.MarkWritten(operand);
            }
        };
        store(sine, x86::xmm14);
        store(cosine, x86::xmm13);
        a.jmp(done);

        // The x87 instructions, as they were.
        a.bind(fallback);
        const auto x87 = [&](const ZydisDecodedOperand& operand, auto&& emit)
        {
            if (const std::optional<x86::Mem> memory = emitter.GetMemory(operand))
            {
                emit(*memory);
            }
        };
        x87(x, [&](x86::Mem memory)
        {
            a.fld(memory);
        });
        a.fsin();
        x87(sine, [&](x86::Mem memory)
        {
            a.fstp(memory);
        });
        emitter.MarkWritten(sine);
        x87(x, [&](x86::Mem memory)
        {
            a.fld(memory);
        });
        a.fcos();
        x87(cosine, [&](x86::Mem memory)
        {
            a.fstp(memory);
        });
        emitter.MarkWritten(cosine);

        a.bind(done);
        if (keepFlags)
        {
            a.popfq();
        }
        return true;
    }
}
