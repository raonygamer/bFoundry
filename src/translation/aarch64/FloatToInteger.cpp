#include <foundry/translation/FloatToInteger.hpp>

namespace foundry::translation
{
    bool FloatToInteger::Translate(bjit::translate::RuleEmitter& emitter, std::uint32_t) const
    {
        auto& a = emitter.GetAssembler();
        const auto value = emitter.TruncateFloat();
        a.mov(emitter.GetHostRegister(ZYDIS_REGISTER_EAX), value.w());
        a.lsr(emitter.GetHostRegister(ZYDIS_REGISTER_EDX).x(), value, 32);
        if (emitter.GetInstruction().Address == entry)
        {
            emitter.ReturnFromFunction(0);
        }
        return true;
    }
}
