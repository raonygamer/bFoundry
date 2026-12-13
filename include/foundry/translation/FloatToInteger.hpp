#pragma once

#include <foundry/Export.hpp>

#include <bjit/guest/Memory.hpp>
#include <bjit/translate/Rule.hpp>

namespace foundry::translation
{
    // The C runtime's float-to-integer conversion, _ftol2 (0xA34D4): ST0 truncated to a
    // 64-bit integer in EDX:EAX, and popped. With x87 rounding to nearest, it rounds with
    // FISTP, loads the integer back and corrects it toward zero from the difference, which
    // took 2.1% of the title's code in a level. The function's first block becomes the
    // conversion alone, truncated whatever the rounding, and its return: FISTTP and the two
    // loads, which needs SSE3, which every amd64 processor bRunner runs on has but the
    // oldest. Without it, the function runs as it is.
    class FOUNDRY_API FloatToInteger final : public bjit::translate::Rule
    {
    public:
        // functionAddress: the function's address in the release being run, checked to hold its code.
        explicit FloatToInteger(bjit::guest::Address functionAddress) noexcept :
            entry(functionAddress)
        {
        }

        std::string_view GetName() const noexcept override
        {
            return "ftol2";
        }

        std::uint32_t Match(const bjit::translate::RuleContext& context) const override;
        bool Translate(bjit::translate::RuleEmitter& emitter, std::uint32_t count) const override;
        // The function's first block, up to the JE that ends it, in libhat's notation.
        static constexpr std::string_view Code = "55 8B EC 83 EC 20 83 E4 F0 D9 C0 D9 54 24 18 DF 7C 24 10 DF 6C 24 10 8B 54 24 18 8B 44 24 10 85 C0 74 3C";
        // Its instructions.
        static constexpr std::uint32_t Instructions = 12;

    private:
        bjit::guest::Address entry;
    };
}
