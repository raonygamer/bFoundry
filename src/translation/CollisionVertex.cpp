#include <foundry/translation/CollisionVertex.hpp>

#include <array>

namespace foundry::translation
{
    std::uint32_t CollisionVertex::Match(const bjit::translate::RuleContext& context) const
    {
        if (context.GetInstruction().Address != start)
        {
            return 0;
        }

        // From the first signed byte load through ADDPS. Only the three absolute
        // addresses of the scale factors differ between the two releases.
        constexpr std::uint32_t Instructions = 42;
        constexpr std::uint32_t Bytes = 192;
        const auto* last = context.GetAt(Instructions - 1);
        if (!last || last->GetNextAddress() - start != Bytes)
        {
            return 0;
        }

        constexpr std::uint64_t USA = 0x5D9C8394A8AF26FB;
        constexpr std::uint64_t EU = 0xB5D55BA16DEADF1B;
        constexpr std::uint64_t FNVOffset = 14695981039346656037ULL;
        constexpr std::uint64_t FNVPrime = 1099511628211ULL;
        std::uint64_t hash = FNVOffset;
        for (const auto byte : bjit::guest::Load<std::array<std::uint8_t, Bytes>>(start))
        {
            hash = (hash ^ byte) * FNVPrime;
        }
        return hash == USA || hash == EU ? Instructions : 0;
    }
}
