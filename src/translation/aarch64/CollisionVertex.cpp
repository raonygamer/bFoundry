#include <foundry/translation/CollisionVertex.hpp>

namespace foundry::translation
{
    bool CollisionVertex::Translate(bjit::translate::RuleEmitter& emitter, std::uint32_t) const
    {
        using namespace asmjit::a64;
        auto& a = emitter.GetAssembler();
        const auto source = [&](unsigned index)
        {
            return emitter.GetMemory(emitter.GetAt(index)->Operands[1]).value();
        };
        const auto destination = [&](unsigned index)
        {
            return emitter.GetMemory(emitter.GetAt(index)->Operands[0]).value();
        };
        const auto broadcast = [&](Vec reg, unsigned index)
        {
            a.ldr(reg.s(), source(index));
            a.dup(reg.s4(), reg.s(0));
        };

        // Both guest vectors include the same untouched fourth stack word.
        a.ldr(w9, source(11).clone_adjusted(12));
        a.ldr(h1, source(0));
        a.ldrb(w8, source(5));
        a.ins(v1.b(2), w8);
        a.sshll(v1.h8(), v1.b8(), 0);
        a.sshll(v1.s4(), v1.h4(), 0);
        a.scvtf(v1.s4(), v1.s4());
        a.ins(v1.s(3), w9);
        broadcast(v24, 10);
        a.fmul(v1.s4(), v1.s4(), v24.s4());

        // Fetch only the six bytes of the chosen vertex. Its last component
        // may end immediately before an inaccessible page.
        a.ldr(w1, source(6));
        a.add(w2, w2, w2, lsl(1));
        a.add(w1, w1, w2, lsl(1));
        a.ldr(s3, source(15));
        a.ldrh(w8, source(22));
        a.ins(v3.h(2), w8);
        a.ushll(v3.s4(), v3.h4(), 0);
        a.ucvtf(v3.s4(), v3.s4());
        a.ins(v3.s(3), w9);

        // Restore the exact scratch words and registers the following guest
        // store observes. X13 is recomputed immediately before each access.
        broadcast(v2, 28);
        broadcast(v0, 31);
        a.str(d3, source(11));
        a.umov(w8, v3.s(2));
        a.str(w8, destination(27));
        a.str(s2, destination(30));
        a.str(s0, destination(34));
        a.add(w1, w4, 12);
        a.add(w2, w4, 8);
        a.mov(w6, w2);
        a.fdiv(v3.s4(), v3.s4(), v2.s4());
        a.fmul(v3.s4(), v3.s4(), v0.s4());
        a.fadd(v3.s4(), v3.s4(), v1.s4());
        return true;
    }
}
