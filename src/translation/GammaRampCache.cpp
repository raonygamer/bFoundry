#include <foundry/translation/GammaRampCache.hpp>

#include <foundry/translation/CodeHash.hpp>

#include <foundry/Logger.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <bit>
#include <cstring>

namespace foundry::translation
{
    namespace
    {
        /// The first index store after XOR EDI, EDI and the jump to the ramp loop.
        constexpr game::CodeSite FirstIndex = { 0x0017634E, "89 7C 24 0C EB 0C" };
        /// First instruction after the backward branch, loading the Direct3D device.
        constexpr game::CodeSite Compare = { 0x0017643F, "A1 ? ? ? ? 8B B0 0C 24 00 00" };
    }

    GammaRampCache::GammaRampCache(bjit::guest::Machine& machine) :
        hooks(machine)
    {
        if (!black::Display::ActiveGammaRamp || !game::Present(game::CodeSearch(machine), "gamma ramp", std::array{ FirstIndex, Compare }))
        {
            return;
        }

        constexpr std::size_t Bytes = Compare.Address.Value + 5 - FirstIndex.Address.Value;
        constexpr std::uint64_t USA = 0x1E312CF3E54B4AEF;
        constexpr std::uint64_t EU = 0xC4ECA2B55729E993;
        const std::uint64_t hash = CodeHash<Bytes>(FirstIndex.Address);
        if (hash != USA && hash != EU)
        {
            Logger::Warn("translation: gamma ramp disabled: unrecognized loop");
            return;
        }

        hooks.HookInstruction(FirstIndex.Address, [this](bjit::hook::InstructionContext& context)
        {
            Begin(context);
        });
        hooks.HookInstruction(Compare.Address, [this](bjit::hook::InstructionContext& context)
        {
            Finish(context);
        });
    }

    std::optional<GammaRampCache::Inputs> GammaRampCache::Read(bjit::hook::InstructionContext& context) noexcept
    {
        constexpr std::uint16_t ExceptionMasks = 0x3F;
        const GPointer<const black::Display> display(context.GetRegister(bjit::guest::Register::ESI));
        if (!display || (context.GetFPUControl() & ExceptionMasks) != ExceptionMasks)
        {
            return std::nullopt;
        }
        const auto& gains = display->GammaGains;
        const auto values = std::bit_cast<std::array<std::uint32_t, 5>>(std::array{ gains[0], gains[1], gains[2], display->Fade, display->Brightness });
        if (std::ranges::any_of(values, [](std::uint32_t bits)
        {
            constexpr std::uint32_t Exponent = 0x7F800000;
            return (bits & Exponent) == Exponent || ((bits & Exponent) == 0 && (bits & 0x007FFFFF) != 0);
        }))
        {
            return std::nullopt;
        }
        return Inputs{ context.GetThread(), display, context.GetFPUControl(), values };
    }

    void GammaRampCache::Begin(bjit::hook::InstructionContext& context)
    {
        const std::scoped_lock lock(mutex);
        auto& index = context.GetRegister(bjit::guest::Register::EDI);
        const auto inputs = Read(context);
        if (index == 0 && completed && inputs == completed && std::memcmp(&output, black::Display::ActiveGammaRamp.Get(), sizeof(output)) == 0)
        {
            // Run the last iteration so the title leaves its own registers, scratch slots
            // and integer flags, then compares and queues the device ramp even on a cache hit.
            index = output.Red.size() - 1;
            return;
        }
        completed.reset();
        pending = index == 0 ? inputs : std::nullopt;
    }

    void GammaRampCache::Finish(bjit::hook::InstructionContext& context)
    {
        const std::scoped_lock lock(mutex);
        if (pending && context.GetRegister(bjit::guest::Register::EDI) == output.Red.size() && pending == Read(context))
        {
            output = *black::Display::ActiveGammaRamp;
            completed = pending;
        }
        pending.reset();
    }
}
