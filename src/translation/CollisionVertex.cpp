#include <foundry/translation/CollisionVertex.hpp>

#include <foundry/translation/CodeHash.hpp>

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
        const std::uint64_t hash = CodeHash<Bytes>(start);
        return hash == USA || hash == EU ? Instructions : 0;
    }
}
