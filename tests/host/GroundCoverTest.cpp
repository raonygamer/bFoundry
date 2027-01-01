#include "Check.hpp"

#include <foundry/display/GroundCover.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Capture ordered draws and changes to resident placement words.
        struct CoverRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .Buffers = true, .MaxVertexStorageBytes = 65536 }; ///< Simulated device.
            std::vector<render::IndexedDraw> Ranges;                                             ///< Most recent batch.
            std::vector<std::size_t> Uploads;                                                    ///< Sample bytes transferred.
            float First = 0;                                                                     ///< X coordinate of the most distant visible patch.
            unsigned Batches = 0;                                                                ///< Number of draw commands.

            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            void UpdateBuffer(render::BufferHandle, std::size_t, std::span<const std::byte> bytes) override
            {
                Uploads.push_back(bytes.size());
            }

            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch& indexed) override
            {
                ++Batches;
                Ranges.assign(indexed.Ranges.begin(), indexed.Ranges.end());
                if (call.VertexStorage && call.VertexUniforms.Bytes.size() >= 144)
                    std::memcpy(&First, call.VertexUniforms.Bytes.data() + 112, sizeof(First));
            }
        };

        /// Distance sorting affects instance order without invalidating the placement storage.
        const TestCase GroundBatches("Ground cover sorts, merges adjacent strip prefixes and reuses packed samples", []
        {
            bjit::guest::Machine machine;
            constexpr auto Base = support::MemoryWatch::PhysicalWindow;
            constexpr auto Size = support::MemoryWatch::PhysicalSize;
            if (machine.ReserveMemory(Base, Base + Size, Size) != Base || !machine.CommitMemory(Base, 4096))
            {
                RUNNER_CHECK(false);
                return;
            }
            black::GrassField field{};
            field.Lengths = GPointer<const std::uint16_t>(Base);
            bjit::guest::Store(Base, std::uint16_t(8));
            bjit::guest::Store(Base + 2, std::uint16_t(17));
            field.Levels = 3;
            field.VisibleCount = 3;
            for (std::uint32_t i = 0; i < 3; ++i)
            {
                const GPointer<black::GrassPatch> patch(Base + 128 + i * 32);
                patch->Center[0] = 10.f + i;
                patch->Samples = GPointer<const std::uint32_t>(Base + 512 + i * 16);
                patch->Count = 2;
                const GPointer<GPointer<const black::GrassPatch>> slot(Base + 32 + i * 4);
                *slot = patch;
                auto& item = field.Visible[i];
                item.Patch = slot;
                item.Distance = 2.f * i;
                item.Count = i ? 3 : 1;
            }

            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<CoverRecorder>();
                const auto* log = device.get();
                render::Renderer renderer(std::move(device), threaded);
                support::MemoryWatch watch;
                display::GroundCover cover(renderer);
                const auto frame = [&]
                {
                    renderer.BeginPass({ 1 }, {}, { 64, 64 }, false);
                    const auto count = cover.Record(watch, { 1, { 64, 64 } }, field, { 0.f, 1.f }, {}, { 2 }, 17, -2);
                    renderer.Present({ 1 }, { 64, 64 }, render::Format::BGRA8);
                    renderer.Finish();
                    return count;
                };
                field.Visible[0].Distance = 0.f;
                field.VisibleCount = 3;
                RUNNER_CHECK(frame() == 3 && log->Batches == 1 && log->First == 12.f);
                RUNNER_CHECK(log->Ranges.size() == 2 && log->Ranges.at(0).Count == 17 && log->Ranges.at(0).InstanceCount == 2);
                RUNNER_CHECK(log->Ranges.at(1).FirstInstance == 2 && log->Ranges.at(1).Count == 8 && log->Ranges.at(1).VertexOffset == -2);
                field.Visible[0].Distance = 3.f;
                RUNNER_CHECK(frame() == 3 && log->Ranges.size() == 3 && log->Uploads.size() == 3);
                bjit::guest::Store(Base + 512, threaded ? 2u : 1u);
                RUNNER_CHECK(frame() == 3 && log->Uploads.size() == 4 && log->Uploads.back() == 8);
                field.VisibleCount = 65;
                RUNNER_CHECK(frame() == 0 && log->Batches == 3);
            }
        });
    }
}
