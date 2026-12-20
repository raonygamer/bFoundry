#include <foundry/translation/SineCosine.hpp>

namespace foundry::translation
{
    bool SineCosine::Translate(bjit::translate::RuleEmitter& emitter, std::uint32_t) const
    {
        using namespace asmjit::a64;
        auto& a = emitter.GetAssembler();
        const auto& input = emitter.GetAt(0)->Operands[0];
        const auto& sine = emitter.GetAt(2)->Operands[0];
        const auto& cosine = emitter.GetAt(5)->Operands[0];

        // Match has proved both loads see the same float and all accesses are flat.
        a.ldr(s24, emitter.GetMemory(input).value());
        a.fcvt(d24, s24);
        emitter.SineCosine(d24, d25, d26);
        a.fcvt(s25, d25);
        a.fcvt(s26, d26);
        a.str(s25, emitter.GetMemory(sine).value());
        emitter.MarkWritten(sine);
        a.str(s26, emitter.GetMemory(cosine).value());
        emitter.MarkWritten(cosine);
        return true;
    }
}
