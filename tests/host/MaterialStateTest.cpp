#include "Check.hpp"

#include <foundry/display/MaterialState.hpp>

#include <array>

namespace foundry::host::tests
{
    namespace
    {
        const TestCase MaterialCache("RenderWare initializes queried settings and commits only queued material changes", []
        {
            using display::MaterialState;
            using Render = std::array<std::uint32_t, MaterialState::Settings>;
            using Stage = std::array<std::uint32_t, MaterialState::Stages * MaterialState::SamplerSettings>;
            using Slots = std::array<std::uint32_t, MaterialState::Stages>;
            Render render = {}, changed = {}, changes = {};
            Stage samplers = {}, stageChanged = {}, stageChanges = {};
            Slots counts = {}, textures = {}, applied = {};
            std::uint32_t count = 0;
            const MaterialState cache = { render, changed, changes, count, samplers, stageChanged, stageChanges, counts, textures, applied };
            d3d::layout::PresentParameters parameters = {};
            parameters.FullScreenPresentationInterval = 0x80000002;
            parameters.MultiSampleType = 0x11;
            cache.Open(parameters);
            RUNNER_CHECK(render[0x39] == 0x203 && render[0x3E] == 0x302 && render[0x3F] == 0x303);
            RUNNER_CHECK(render[0x7F] == parameters.FullScreenPresentationInterval && render[0x7E] == 1);
            RUNNER_CHECK(render[0x8F] == 1 && render[0x99] == 0xFFFFFFFF);
            for (std::uint32_t i = 0; i < MaterialState::Stages; ++i)
            {
                RUNNER_CHECK(samplers[0x30 + i] == (i ? 1 : 2) && samplers[0x70 + i] == i);
                RUNNER_CHECK(samplers[0x74 + i] == 0xFF000000);
            }

            changed[0x40] = changed[0x41] = 1;
            changes[0] = 0x40;
            count = 1;
            render[0x40] = 0;
            counts[1] = 2;
            counts[3] = 1;
            stageChanges[1] = 0;
            stageChanges[5] = 31;
            stageChanges[3] = 3;
            stageChanged[1] = stageChanged[2] = stageChanged[15] = stageChanged[125] = 1;
            textures = { 0, 0x1000, 0, 0x2000 };
            cache.Apply();
            RUNNER_CHECK(!count && !changed[0x40] && changed[0x41] && !render[0x40]);
            RUNNER_CHECK(!stageChanged[1] && stageChanged[2] && !stageChanged[15] && !stageChanged[125]);
            RUNNER_CHECK(applied == textures && counts == Slots{});
            parameters.MultiSampleType = 0x1121;
            cache.Open(parameters);
            RUNNER_CHECK(render[0x7E] == 4 && render[0x9A] == 1 && render[0x9B] == 1);
            RUNNER_CHECK(render[0x40] == 1 && applied == Slots{} && textures == Slots{});
            RUNNER_CHECK(changed == Render{} && stageChanged == Stage{});
            parameters.MultiSampleType = 0x1222;
            cache.Open(parameters);
            RUNNER_CHECK(render[0x7E] == 5 && render[0x9A] == 2 && render[0x9B] == 2);
        });
    }
}
