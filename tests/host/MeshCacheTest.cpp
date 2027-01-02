#include "Check.hpp"

#include <foundry/display/MeshCache.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

namespace foundry::host::tests
{
    namespace
    {
        /// Observe section order and independently updated geometry on playback.
        struct MeshRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .Buffers = true, .MaxVertexStorageBytes = 65536 };
            std::vector<render::IndexedDraw> Ranges;
            std::vector<std::pair<std::size_t, std::size_t>> Uploads;
            render::BufferHandle Table;
            unsigned Batches = 0;
            unsigned Retired = 0;

            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            void CreateBuffer(render::BufferHandle handle, std::size_t, render::BufferUsage usage) override
            {
                if (usage == render::BufferUsage::VertexStorage)
                    Table = handle;
            }

            void DestroyBuffer(render::BufferHandle handle) override
            {
                if (handle != Table)
                    ++Retired;
            }

            void UpdateBuffer(render::BufferHandle handle, std::size_t offset, std::span<const std::byte> bytes) override
            {
                if (handle != Table)
                    Uploads.emplace_back(offset, bytes.size());
            }

            void Draw(const render::PassInfo&, const render::DrawCall&, const render::IndexedBatch& indexed) override
            {
                ++Batches;
                Ranges.assign(indexed.Ranges.begin(), indexed.Ranges.end());
            }
        };

        const TestCase MeshBatches("Mesh strips share a vertex window and packed index buffer without merging primitives", []
        {
            bjit::guest::Machine machine;
            constexpr auto Base = support::MemoryWatch::PhysicalWindow;
            constexpr auto Size = support::MemoryWatch::PhysicalSize;
            if (machine.ReserveMemory(Base, Base + Size, Size) != Base || !machine.CommitMemory(Base, 4096))
            {
                RUNNER_CHECK(false);
                return;
            }
            black::DrawMesh mesh{};
            mesh.Strips = GPointer<const black::DrawStrip>(Base);
            mesh.Count = 2;
            mesh.Stride = 16;
            mesh.VertexOffset = 1024;
            auto* strips = bjit::guest::ToPointer<black::DrawStrip>(Base);
            for (bool threaded : { false, true })
            {
                for (unsigned i = 0; i < 2; ++i)
                {
                    strips[i].Primitive = 6;
                    strips[i].Count = 3 + i;
                    const auto address = Base + 512 + i * 64;
                    strips[i].Indices = GPointer<const std::uint16_t>(address);
                    for (unsigned j = 0; j < strips[i].Count; ++j)
                        bjit::guest::Store(address + j * 2, static_cast<std::uint16_t>(j + (i ? 2 : 6)));
                }
                auto backend = std::make_unique<MeshRecorder>();
                const auto& log = *backend;
                render::Renderer renderer(std::move(backend), threaded);
                support::MemoryWatch watch;
                graphics::Scene scene(renderer, 8);
                graphics::Provider owner(scene);
                const auto object = owner.Spawn({}).value();
                const graphics::View views[] = { { 1, { 64, 64 } } };
                display::MeshCache cache(renderer, watch);
                render::DrawCall draw;
                const auto frame = [&](bool visible)
                {
                    RUNNER_CHECK(scene.Seal(views, false));
                    renderer.BeginPass({ 1 }, {}, { 64, 64 }, false);
                    const auto count = visible ? cache.Record(owner, object, mesh, draw) : 0;
                    cache.EndFrame();
                    renderer.Present({ 1 }, { 64, 64 }, render::Format::BGRA8);
                    scene.EndFrame();
                    renderer.Finish();
                    return count;
                };
                RUNNER_CHECK(frame(true) == 2 && log.Batches == 1 && log.Ranges.size() == 2);
                RUNNER_CHECK(log.Ranges.at(0).VertexOffset == -2 && log.Ranges.at(1).VertexOffset == -2);
                RUNNER_CHECK(log.Ranges.at(0).FirstIndex == 0 && log.Ranges.at(1).FirstIndex == 3);
                RUNNER_CHECK(log.Ranges.at(1).FirstInstance == 1 && log.Ranges.at(1).Count == 4);
                RUNNER_CHECK(log.Uploads.size() == 3 && log.Uploads.front().second == 7 * 16);
                RUNNER_CHECK(frame(true) == 2 && log.Uploads.size() == 3);
                bjit::guest::ToPointer<std::uint16_t>(strips[1].Indices.GetAddress())[1] = 4;
                RUNNER_CHECK(frame(true) == 2 && log.Uploads.size() == 4);
                RUNNER_CHECK(log.Uploads.back().first == 6 && log.Uploads.back().second == 8);
                strips[1].Primitive = 0;
                RUNNER_CHECK(frame(true) == 1 && log.Ranges.front().VertexOffset == -6);
                strips[1].Primitive = 6;
                RUNNER_CHECK(frame(true) == 2 && log.Ranges.back().FirstIndex == 3);
                const auto retired = log.Retired;
                RUNNER_CHECK(!frame(false) && log.Retired == retired);
                RUNNER_CHECK(!frame(false) && log.Retired == retired + 2);
            }
        });
    }
}
