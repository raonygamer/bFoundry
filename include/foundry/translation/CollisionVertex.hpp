#pragma once

#include <foundry/Export.hpp>

#include <bjit/translate/Rule.hpp>

namespace foundry::translation
{
    /// Unpacks the three coordinates of a collision mesh vertex together.
    ///
    /// @note The USA and EU mesh walkers pass a vertex index in EDX and the mesh in ECX.
    ///       Three calls supply the triangle that the segment test consumes. The routine
    ///       stores the four-lane result through EAX after the arithmetic this rule takes.
    class FOUNDRY_API CollisionVertex final : public bjit::translate::Rule
    {
    public:
        /// @param first Address of the first coordinate load in the running release.
        explicit CollisionVertex(bjit::guest::Address first) noexcept :
            start(first)
        {
        }

        /// @return The rule's label in translation logs.
        std::string_view GetName() const noexcept override
        {
            return "collision-vertex";
        }

        /// @param context The original i386 block at a candidate instruction.
        /// @return The unpack span, or zero if its code differs or the block ends early.
        std::uint32_t Match(const bjit::translate::RuleContext& context) const override;

        /// @param emitter The host code generator and guest addressing mode.
        /// @param count Number of instructions matched.
        /// @return Whether the host can emit the packed conversions.
        bool Translate(bjit::translate::RuleEmitter& emitter, std::uint32_t count) const override;

    private:
        bjit::guest::Address start; ///< First coordinate load, after the stack frame is set up.
    };
}
