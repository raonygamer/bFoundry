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

        bool generalOrNone(ZydisRegister reg) noexcept
        {
            return reg == ZYDIS_REGISTER_NONE || (reg >= ZYDIS_REGISTER_EAX && reg <= ZYDIS_REGISTER_EDI);
        }

        // A 32-bit float in memory, through the flat segments, as the emitter reaches it.
        bool isFloat(const ZydisDecodedOperand& operand) noexcept
        {
            const ZydisRegister segment = operand.mem.segment;
            return operand.type == ZYDIS_OPERAND_TYPE_MEMORY && operand.mem.type == ZYDIS_MEMOP_TYPE_MEM && operand.size == 32 && (segment == ZYDIS_REGISTER_DS || segment == ZYDIS_REGISTER_SS) && generalOrNone(operand.mem.base) && generalOrNone(operand.mem.index);
        }

        bool sameAddress(const ZydisDecodedOperand& a, const ZydisDecodedOperand& b) noexcept
        {
            return a.mem.segment == b.mem.segment && a.mem.base == b.mem.base && a.mem.index == b.mem.index && a.mem.scale == b.mem.scale && a.mem.disp.value == b.mem.disp.value;
        }

        // Whether a 4-byte store to a cannot reach the 4 bytes at b: both off the same
        // registers, apart.
        bool apart(const ZydisDecodedOperand& a, const ZydisDecodedOperand& b) noexcept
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
        const bjit::DecodedInstruction* step(const bjit::TranslationContext& context, std::uint32_t offset, ZydisMnemonic mnemonic, bool memory)
        {
            const bjit::DecodedInstruction* const decoded = context.at(offset);
            if (!decoded || decoded->Instruction.mnemonic != mnemonic || decoded->Instruction.operand_count_visible != (memory ? 1 : 0))
            {
                return nullptr;
            }
            if (memory && !isFloat(decoded->Operands[0]))
            {
                return nullptr;
            }
            return decoded;
        }

        x86::Mem at(const x86::Mem& constants, Constant index)
        {
            x86::Mem field = constants;
            field.add_offset(static_cast<std::int64_t>(index) * 8);
            return field;
        }
    }

    std::uint32_t SineCosine::match(const bjit::TranslationContext& context) const
    {
        const bjit::DecodedInstruction* const loadSine = step(context, 0, ZYDIS_MNEMONIC_FLD, true);
        const bjit::DecodedInstruction* const sine = step(context, 1, ZYDIS_MNEMONIC_FSIN, false);
        const bjit::DecodedInstruction* const storeSine = step(context, 2, ZYDIS_MNEMONIC_FSTP, true);
        const bjit::DecodedInstruction* const loadCosine = step(context, 3, ZYDIS_MNEMONIC_FLD, true);
        const bjit::DecodedInstruction* const cosine = step(context, 4, ZYDIS_MNEMONIC_FCOS, false);
        const bjit::DecodedInstruction* const storeCosine = step(context, 5, ZYDIS_MNEMONIC_FSTP, true);
        if (!loadSine || !sine || !storeSine || !loadCosine || !cosine || !storeCosine)
        {
            return 0;
        }
        const ZydisDecodedOperand& x = loadSine->Operands[0];
        // Both of x, which the sine's store leaves alone.
        if (!sameAddress(x, loadCosine->Operands[0]) || !apart(storeSine->Operands[0], x))
        {
            return 0;
        }
        return 6;
    }

    bool SineCosine::translate(bjit::TranslationEmitter& emitter, std::uint32_t count) const
    {
        x86::Assembler& a = emitter.assembler();
        const ZydisDecodedOperand& x = emitter.at(0)->Operands[0];
        const ZydisDecodedOperand& sine = emitter.at(2)->Operands[0];
        const ZydisDecodedOperand& cosine = emitter.at(5)->Operands[0];
        const x86::Mem constants = emitter.constant(std::as_bytes(std::span(Constants)), 16);
        const bool keepFlags = emitter.flagsLiveAfter(count);
        Label fallback = a.new_label();
        Label done = a.new_label();

        if (keepFlags)
        {
            a.pushfq();
        }
        // XMM8 holds the guest's ST(0), which the code computes in all the same: kept on
        // the stack meanwhile. LEA leaves the flags.
        a.lea(x86::rsp, x86::ptr(x86::rsp, -16));
        a.movups(x86::ptr(x86::rsp), x86::xmm8);
        // XMM8 = x, if |x| is below the limit.
        const std::optional<x86::Mem> input = emitter.memory(x);
        if (!input)
        {
            a.jmp(fallback);
        }
        else
        {
            a.cvtss2sd(x86::xmm8, *input);
        }
        a.movapd(x86::xmm9, x86::xmm8);
        a.andpd(x86::xmm9, at(constants, AbsoluteMask));
        a.ucomisd(x86::xmm9, at(constants, Limit));
        a.jae(fallback);
        a.jp(fallback);

        // k = x × 2/π rounded, as R14's low bits and in XMM9; r = x - k × π/2 in XMM8.
        a.movapd(x86::xmm9, x86::xmm8);
        a.mulsd(x86::xmm9, at(constants, TwoOverPi));
        a.addsd(x86::xmm9, at(constants, RoundingMagic));
        a.movq(x86::r14, x86::xmm9);
        a.subsd(x86::xmm9, at(constants, RoundingMagic));
        for (const Constant part : { HalfPi1, HalfPi2, HalfPi3 })
        {
            a.movapd(x86::xmm10, x86::xmm9);
            a.mulsd(x86::xmm10, at(constants, part));
            a.subsd(x86::xmm8, x86::xmm10);
        }
        // z = r² in XMM9.
        a.movapd(x86::xmm9, x86::xmm8);
        a.mulsd(x86::xmm9, x86::xmm9);
        // sin r in XMM10.
        a.movsd(x86::xmm10, at(constants, S6));
        for (const Constant term : { S5, S4, S3, S2, S1 })
        {
            a.mulsd(x86::xmm10, x86::xmm9);
            a.addsd(x86::xmm10, at(constants, term));
        }
        a.mulsd(x86::xmm10, x86::xmm9);
        a.mulsd(x86::xmm10, x86::xmm8);
        a.addsd(x86::xmm10, x86::xmm8);
        // cos r in XMM12.
        a.movsd(x86::xmm11, at(constants, C6));
        for (const Constant term : { C5, C4, C3, C2, C1 })
        {
            a.mulsd(x86::xmm11, x86::xmm9);
            a.addsd(x86::xmm11, at(constants, term));
        }
        a.mulsd(x86::xmm11, x86::xmm9);
        a.mulsd(x86::xmm11, x86::xmm9);
        a.movapd(x86::xmm8, x86::xmm9);
        a.mulsd(x86::xmm8, at(constants, Half));
        a.movsd(x86::xmm12, at(constants, One));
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
            if (const std::optional<x86::Mem> target = emitter.memory(operand))
            {
                a.movss(*target, value);
                emitter.markWritten(operand);
            }
        };
        store(sine, x86::xmm14);
        store(cosine, x86::xmm13);
        a.jmp(done);

        // The x87 instructions, as they were.
        a.bind(fallback);
        const auto x87 = [&](const ZydisDecodedOperand& operand, auto&& emit)
        {
            if (const std::optional<x86::Mem> memory = emitter.memory(operand))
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
        emitter.markWritten(sine);
        x87(x, [&](x86::Mem memory)
        {
            a.fld(memory);
        });
        a.fcos();
        x87(cosine, [&](x86::Mem memory)
        {
            a.fstp(memory);
        });
        emitter.markWritten(cosine);

        a.bind(done);
        a.movups(x86::xmm8, x86::ptr(x86::rsp));
        a.lea(x86::rsp, x86::ptr(x86::rsp, 16));
        if (keepFlags)
        {
            a.popfq();
        }
        return true;
    }

    bool SineCosine::translateIR(bjit::IREmitter& emitter, std::uint32_t) const
    {
        using bjit::IRType;
        const bjit::IRValue x = emitter.convert(bjit::IRConversion::FloatToFloat, IRType::F64, emitter.load(IRType::F32, emitter.at(0)->Operands[0]));
        const bjit::IRValue sine = emitter.unary(bjit::IROperation::FSin, x);
        const bjit::IRValue cosine = emitter.unary(bjit::IROperation::FCos, x);
        emitter.store(emitter.at(2)->Operands[0], emitter.convert(bjit::IRConversion::FloatToFloat, IRType::F32, sine));
        emitter.store(emitter.at(5)->Operands[0], emitter.convert(bjit::IRConversion::FloatToFloat, IRType::F32, cosine));
        return true;
    }
}
