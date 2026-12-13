#include <foundry/translation/CollisionVertex.hpp>

namespace foundry::translation
{
    bool CollisionVertex::Translate(bjit::translate::RuleEmitter& emitter, std::uint32_t) const
    {
        using namespace asmjit;
        x86::Assembler& a = emitter.GetAssembler();
        // All the loads in the verified span use flat memory and at most one
        // base register. GetMemory supplies the release's addresses and arena base.
        const auto source = [&](std::uint32_t index)
        {
            return emitter.GetMemory(emitter.GetAt(index)->Operands[1]).value();
        };
        const auto broadcast = [&](x86::Vec target, std::uint32_t index)
        {
            a.movss(target, source(index));
            a.shufps(target, target, 0);
        };

        // Both aligned vector loads include the same untouched fourth stack word.
        // Keep its bits, including NaNs, for both of the guest's packed operations.
        const auto coordinates = source(11);
        auto fourth = coordinates.clone_adjusted(12);
        fourth.set_size(4);
        a.movss(x86::xmm8, fourth);
        a.pslldq(x86::xmm8, 12);

        // Sign-extend three bytes without reading beyond the cell coordinates.
        auto firstPair = source(0);
        firstPair.set_size(2);
        a.movzx(x86::esi, firstPair);
        a.movd(x86::xmm1, x86::esi);
        a.movzx(x86::esi, source(5));
        a.pinsrw(x86::xmm1, x86::esi, 1);
        a.mov(x86::ecx, source(6));
        a.punpcklbw(x86::xmm1, x86::xmm1);
        a.punpcklwd(x86::xmm1, x86::xmm1);
        a.psrad(x86::xmm1, 24);
        a.cvtdq2ps(x86::xmm1, x86::xmm1);
        a.por(x86::xmm1, x86::xmm8);
        broadcast(x86::xmm9, 10);
        a.mulps(x86::xmm1, x86::xmm9);

        // The index addresses six bytes. A wider read can cross the end of the mesh.
        a.lea(x86::edx, x86::ptr(x86::rdx, x86::rdx, 1));
        a.lea(x86::ecx, x86::ptr(x86::rcx, x86::rdx, 1));
        auto vertex = source(15);
        vertex.set_size(4);
        a.movd(x86::xmm3, vertex);
        a.pinsrw(x86::xmm3, source(22), 2);
        a.pxor(x86::xmm10, x86::xmm10);
        a.punpcklwd(x86::xmm3, x86::xmm10);
        a.cvtdq2ps(x86::xmm3, x86::xmm3);
        a.por(x86::xmm3, x86::xmm8);

        // Preserve the guest's final stack slots, scratch pointers and arithmetic
        // flags. The output store and return still use the normal translation.
        broadcast(x86::xmm2, 28);
        broadcast(x86::xmm0, 31);
        auto firstTwo = coordinates;
        firstTwo.set_size(8);
        a.movlps(firstTwo, x86::xmm3);
        a.pshufd(x86::xmm9, x86::xmm3, 2);
        a.movss(emitter.GetMemory(emitter.GetAt(27)->Operands[0]).value(), x86::xmm9);
        a.movss(emitter.GetMemory(emitter.GetAt(30)->Operands[0]).value(), x86::xmm2);
        a.movss(emitter.GetMemory(emitter.GetAt(34)->Operands[0]).value(), x86::xmm0);
        a.lea(x86::ecx, x86::ptr(x86::r9, 12));
        a.lea(x86::edx, x86::ptr(x86::r9, 8));
        a.mov(x86::esi, x86::edx);
        a.divps(x86::xmm3, x86::xmm2);
        a.mulps(x86::xmm3, x86::xmm0);
        a.addps(x86::xmm3, x86::xmm1);
        return true;
    }
}
