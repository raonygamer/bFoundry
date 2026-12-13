#pragma once

#include <foundry/Export.hpp>

#include <bjit/guest/Memory.hpp>
#include <bjit/translate/Rule.hpp>

namespace foundry::translation
{
    /// Replaces the C runtime's _ftol2 with an SSE3 truncation and a return where the host supports it.
    ///
    /// @note At 0xA34D4 BLACK pops ST0 and returns a 64-bit integer in EDX:EAX. With x87 rounding to nearest,
    ///       FISTP rounds, then the routine reloads the integer and corrects toward zero from the difference.
    ///       This accounted for 2.1% of title code in a level. FISTTP and two loads truncate regardless of
    ///       rounding mode on all but the oldest amd64 processors.
    class FOUNDRY_API FloatToInteger final : public bjit::translate::Rule
    {
    public:
        /// Restricts the rule to a verified conversion routine.
        ///
        /// @param functionAddress Address checked against Code in the running release.
        explicit FloatToInteger(bjit::guest::Address functionAddress) noexcept :
            entry(functionAddress)
        {
        }

        /// Identifies the optimization in translation diagnostics.
        ///
        /// @return The rule label.
        std::string_view GetName() const noexcept override
        {
            return "ftol2";
        }

        /// Checks the entry address, span and terminating conditional jump.
        ///
        /// @param context Candidate instruction and its decoded block.
        /// @return Instruction count or zero for another address or incomplete block.
        std::uint32_t Match(const bjit::translate::RuleContext& context) const override;
        /// Emits FISTTP and returns through the caller's original stack.
        ///
        /// @note The compiled C callers do not rely on the outgoing flags or ECX.
        /// @param emitter Generator positioned at the matched sequence.
        /// @param count Number of instructions claimed by Match.
        /// @return False without SSE3, leaving the original conversion in use.
        bool Translate(bjit::translate::RuleEmitter& emitter, std::uint32_t count) const override;
        /// The function's first block, up to the JE that ends it, in libhat's notation.
        static constexpr std::string_view Code = "55 8B EC 83 EC 20 83 E4 F0 D9 C0 D9 54 24 18 DF 7C 24 10 DF 6C 24 10 8B 54 24 18 8B 44 24 10 85 C0 74 3C";
        /// Number of instructions through the conditional jump.
        static constexpr std::uint32_t Instructions = 12;

    private:
        bjit::guest::Address entry; ///< Verified start of _ftol2 in title memory.
    };
}
