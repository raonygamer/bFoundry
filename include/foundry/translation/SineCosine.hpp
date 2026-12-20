#pragma once

#include <foundry/Export.hpp>

#include <bjit/translate/Rule.hpp>

namespace foundry::translation
{
    /// Computes both trigonometric results with one reduction by π/2 and inline double-precision kernels,
    /// rounding each to a float like FSTP. Results can differ in rare halfway cases.
    ///
    /// @note BLACK inlines `fld x, fsin, fstp s, fld x, fcos, fstp c` on 32-bit floats at 0x15BFED and 0x15C71D.
    ///       Sequential microcoded FSIN and FCOS accounted for 4.4% of title code in a level. On amd64, nonfinite inputs
    ///       and magnitudes of at least 10⁶ still use x87.
    class FOUNDRY_API SineCosine final : public bjit::translate::Rule
    {
    public:
        /// Identifies the optimization in translation diagnostics.
        ///
        /// @return The rule label.
        std::string_view GetName() const noexcept override
        {
            return "sincos";
        }

        /// Checks both loads use the same float and the first store leaves it intact.
        ///
        /// @param context Candidate instruction and its decoded block.
        /// @return Six for the verified pair, zero for unsupported operands or possible input overlap.
        std::uint32_t Match(const bjit::translate::RuleContext& context) const override;
        /// Emits the shared reduction, polynomial evaluation and both stores.
        ///
        /// @param emitter Generator positioned at the matched sequence.
        /// @param count Number of instructions claimed by Match.
        /// @return True after emitting both results and preserving any live flags.
        bool Translate(bjit::translate::RuleEmitter& emitter, std::uint32_t count) const override;
    };
}
