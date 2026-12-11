#pragma once

#include <foundry/Export.hpp>

#include <bjit/TranslationRule.hpp>

namespace foundry::translation
{
    // The sine and cosine of one float, which BLACK's compiler inlines as two x87 runs:
    // fld x; fsin; fstp s; fld x; fcos; fstp c, all on 32-bit floats (as at 0x15BFED and
    // 0x15C71D). FSIN and FCOS are microcoded and slow, run one after the other on the same
    // value; they took 4.4% of the title's code in a level. Here both come from one
    // reduction of x by π/2 and fdlibm's kernels, in doubles, then stored as floats, as
    // FSTP rounds them: the same floats but in rare halfway cases. Where |x| is 10⁶ or more,
    // infinite or not a number, the x87 instructions run as they were, on the host's x87.
    // In bIL, where the sine and cosine of a double are operations of their own, they are
    // those of x, stored as floats, and the x87 stack is left as the two runs leave it,
    // untouched.
    class FOUNDRY_API SineCosine final : public bjit::TranslationRule
    {
    public:
        std::string_view name() const noexcept override
        {
            return "sincos";
        }

        std::uint32_t match(const bjit::TranslationContext& context) const override;
        bool translate(bjit::TranslationEmitter& emitter, std::uint32_t count) const override;
        bool translateIR(bjit::IREmitter& emitter, std::uint32_t count) const override;
    };
}
