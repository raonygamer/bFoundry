#include <foundry/display/MaterialState.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/black/Draw2D.hpp>

#include <algorithm>
#include <bit>

namespace foundry::display
{
    namespace
    {
        /// CPU defaults read by RenderWare's getter and the title's state writers.
        /// @note USA 0x2A07C through 0x2A607. Unselected fields start at zero.
        constexpr auto Defaults = []
        {
            std::array<std::uint32_t, MaterialState::Settings> values = {};
            // Comparison, blend, shade, colour mask and stencil operations.
            values[0x39] = 0x203;
            values[0x3A] = 0x204;
            values[0x3E] = 0x302;
            values[0x3F] = 0x303;
            values[0x40] = values[0x41] = 1;
            values[0x42] = 0x1D01;
            values[0x43] = 0x01010101;
            values[0x44] = values[0x45] = values[0x91] = 0x1E00;
            values[0x46] = 0x207;
            values[0x48] = values[0x49] = 0xFFFFFFFF;
            values[0x4A] = 0x8006;
            values[0x4C] = 4;
            // Fog, material sources and point parameters.
            values[0x5D] = 3;
            constexpr auto One = std::bit_cast<std::uint32_t>(1.f);
            values[0x5F] = values[0x60] = One;
            values[0x69] = values[0x6B] = 1;
            values[0x6A] = values[0x6C] = 2;
            values[0x74] = values[0x78] = values[0x79] = values[0x7A] = values[0x7B] = values[0x7D] = One;
            // Fog colour, fill, depth, winding and sample mask.
            values[0x8A] = 0xFFFFFFFF;
            values[0x8B] = values[0x8C] = 0x1B02;
            values[0x8F] = 1;
            values[0x92] = 0x901;
            values[0x93] = 0x900;
            values[0x98] = 1;
            values[0x99] = 0xFFFFFFFF;
            values[0x9C] = 0x200;
            values[0x9D] = One;
            values[0x9F] = values[0xA1] = values[0xA2] = 1;
            return values;
        }();

        /// @note USA 0x2A79D to 0x2AB84. Only stage zero starts with colour and alpha enabled.
        constexpr auto SamplerDefaults = []
        {
            constexpr auto Slots = MaterialState::Stages;
            std::array<std::uint32_t, Slots * MaterialState::SamplerSettings> values = {};
            for (std::size_t stage = 0; stage < Slots; ++stage)
            {
                for (auto index : { 0, 1, 2, 8, 13, 15, 17, 19, 20 })
                    values[index * Slots + stage] = 1;
                values[3 * Slots + stage] = values[4 * Slots + stage] = 2;
                values[12 * Slots + stage] = values[16 * Slots + stage] = stage ? 1 : 2;
                values[28 * Slots + stage] = static_cast<std::uint32_t>(stage);
                values[29 * Slots + stage] = 0xFF000000;
            }
            return values;
        }();
    }

    void MaterialState::Open(const host::d3d::layout::PresentParameters& parameters) const noexcept
    {
        std::ranges::copy(Defaults, Render.begin());
        Render[0x7F] = parameters.FullScreenPresentationInterval;
        // USA 0x2A60C selects the title's filter and sample settings from the requested pattern.
        const auto samples = [&](std::uint32_t filter, std::uint32_t mode)
        {
            Render[0x7E] = filter;
            Render[0x9A] = Render[0x9B] = mode;
        };
        switch (parameters.MultiSampleType)
        {
        case 0x1021:
            samples(2, 1);
            break;
        case 0x1022:
            samples(2, 2);
            break;
        case 0x1121:
            samples(4, 1);
            break;
        case 0x1222:
        case 0x1233:
            samples(5, 2);
            break;
        case 0x2012:
        case 0x2021:
        case 0x2022:
            samples(2, 0);
            break;
        case 0x2222:
        case 0x2233:
            samples(5, 0);
            break;
        default:
            samples(1, 0);
            break;
        }
        std::ranges::copy(SamplerDefaults, Samplers.begin());
        std::ranges::fill(Changed, 0);
        Count = 0;
        std::ranges::fill(StageChanged, 0);
        std::ranges::fill(StageCounts, 0);
        std::ranges::fill(Textures, 0);
        std::ranges::fill(Applied, 0);
    }

    void MaterialState::Apply() const noexcept
    {
        // USA 0x29EF0. The title only queues a setting again after its dirty flag is cleared.
        for (const auto index : Changes.first(std::min<std::size_t>(Count, Settings)))
            if (index < Settings)
                Changed[index] = 0;
        Count = 0;
        for (std::size_t stage = 0; stage < Stages; ++stage)
        {
            const auto count = std::min<std::size_t>(StageCounts[stage], SamplerSettings);
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto index = StageChanges[i * Stages + stage];
                if (index < SamplerSettings)
                    StageChanged[index * Stages + stage] = 0;
            }
            StageCounts[stage] = 0;
            Applied[stage] = Textures[stage];
        }
    }

    bool MaterialState::Install(HookGroup& hooks)
    {
        using black::Draw2D;
        using black::RenderWareState;
        if (!RenderWareState::SetVertexProgram || !RenderWareState::SetPixelProgram ||
            !RenderWareState::Open || !RenderWareState::Current || !RenderWareState::Parameters || !Draw2D::ApplyMaterial ||
            !Draw2D::RenderStates || !Draw2D::RenderStateChanged || !Draw2D::RenderStateChanges || !Draw2D::RenderStateChangeCount ||
            !Draw2D::StageStates || !Draw2D::StageStateChanged || !Draw2D::StageStateChanges || !Draw2D::StageStateChangeCount ||
            !Draw2D::Material || !Draw2D::AppliedTextures)
            return false;

        const MaterialState cache = {
            std::span<std::uint32_t, Settings>(Draw2D::RenderStates.Get(), Settings),
            std::span<std::uint32_t, Settings>(Draw2D::RenderStateChanged.Get(), Settings),
            std::span<std::uint32_t, Settings>(Draw2D::RenderStateChanges.Get(), Settings),
            *Draw2D::RenderStateChangeCount,
            std::span<std::uint32_t, Stages * SamplerSettings>(Draw2D::StageStates.Get(), Stages * SamplerSettings),
            std::span<std::uint32_t, Stages * SamplerSettings>(Draw2D::StageStateChanged.Get(), Stages * SamplerSettings),
            std::span<std::uint32_t, Stages * SamplerSettings>(Draw2D::StageStateChanges.Get(), Stages * SamplerSettings),
            std::span<std::uint32_t, Stages>(Draw2D::StageStateChangeCount.Get(), Stages),
            std::span<std::uint32_t, Stages>(Draw2D::Material.Get(), Stages),
            std::span<std::uint32_t, Stages>(Draw2D::AppliedTextures.Get(), Stages),
        };
        return hooks.HookFunction(RenderWareState::Open, [cache](auto&)
        {
            *RenderWareState::Current = {};
            cache.Open(*RenderWareState::Parameters);
        }) && hooks.HookFunction(RenderWareState::SetVertexProgram, [](auto&, std::uint32_t program)
        {
            // The title saves and restores this value across draws. The actual shader belongs to the native pipeline.
            RenderWareState::Current->VertexProgram = program;
        }) && hooks.HookFunction(RenderWareState::SetPixelProgram, [](auto&, GPointer<const black::PixelProgram> program)
        {
            auto& selected = RenderWareState::Current->PixelProgram;
            if (selected == program.GetAddress())
                return;
            selected = program.GetAddress();
            // USA 0x2F447 retains the last stage selection on unbind (0x26BD20).
            if (program && program->Data)
                Draw2D::RenderStates[0x88] = program->Data->Stages;
        }) && hooks.HookFunction(Draw2D::ApplyMaterial, [cache](auto&)
        {
            cache.Apply();
        });
    }
}
