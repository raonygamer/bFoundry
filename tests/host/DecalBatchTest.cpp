#include "Check.hpp"

#include <foundry/display/DecalBatch.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <bjit/guest/Machine.hpp>

#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Observe uploads and attachment poses after the title reuses its rings.
        struct DecalRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .Buffers = true, .MaxVertexStorageBytes = 131072 }; ///< One complete impact pool.
            std::vector<std::size_t> Offsets;                                                     ///< Byte addresses in the mark buffer.
            std::vector<std::size_t> Sizes;                                                       ///< Transfers excluding the immutable quad.
            std::vector<std::array<float, 2>> Translations;                                       ///< Prop and component X coordinates.
            unsigned Quads = 0;                                                                   ///< Number of quad uploads.

            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            void UpdateBuffer(render::BufferHandle, std::size_t offset, std::span<const std::byte> bytes) override
            {
                if (bytes.size() == 12)
                    ++Quads;
                else
                {
                    Offsets.push_back(offset);
                    Sizes.push_back(bytes.size());
                }
            }

            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch& indexed) override
            {
                const auto& draws = indexed.Ranges;
                if (!call.VertexStorage || !call.State.DepthBias || call.State.DepthWrite || !call.State.DepthTest || call.State.DepthBiasConstant != -30.f ||
                    draws.size() != 3 || draws[0].InstanceCount != 3 || draws[0].Count != 6 || draws[1].FirstInstance != 2048 || draws[1].VertexOffset != 4 ||
                    draws[2].FirstInstance != 3200 || draws[2].VertexOffset != 52 || call.VertexUniforms.Bytes.size() != 80 + 14 * 48)
                    return;
                auto& positions = Translations.emplace_back();
                const auto* first = call.VertexUniforms.Bytes.data() + 80 + 12;
                std::memcpy(&positions[0], first + 48, sizeof(float));
                std::memcpy(&positions[1], first + 13 * 48, sizeof(float));
            }
        };

        /// Changing a pose leaves the mark table intact, including during a dropped frame.
        const TestCase Decals("Impact rings retain unchanged marks and update attachment poses in order", []
        {
            bjit::guest::Machine machine;
            constexpr bjit::guest::Address Base = 0x10000000;
            if (machine.ReserveMemory(Base, Base + 65536, 65536) != Base || !machine.CommitMemory(Base, 4096))
            {
                RUNNER_CHECK(false);
                return;
            }
            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<DecalRecorder>();
                const auto& log = *device;
                render::Renderer renderer(std::move(device), threaded);
                display::DecalBatch batch(renderer);
                const auto list = std::make_unique<black::DecalList>();
                const GPointer<black::CompoundProp> prop(Base);
                const GPointer<std::int32_t> index(Base + 512);
                const GPointer<black::DrawTransform> pose(Base + 528);
                const GPointer<black::PropModel> model(Base + 592);
                *prop = {};
                *index = 0;
                prop->ShapeCount = prop->Count = 1;
                prop->Object.Model = model.As<void>();
                model->TransformCount = 1;
                prop->TransformIndices = index;
                prop->Transforms = pose;
                prop->Object.Position[0] = 5;
                prop->Root.Rows[3][0] = 10;
                pose->Rows[3][0] = 8;
                const auto owner = prop.As<const black::UnitProp>();
                list->Groups[0] = { 3, 0, 0, 256, {}, 0, 1, {} };
                list->Groups[1] = { 257, 0, 256, 256, {}, 0, 1, {} };
                list->Groups[8] = { 1, 0, 2048, 96, owner, 0, 1, {} };
                list->Groups[20] = { 1, 0, 3200, 32, owner, 0, 1, {} };
                render::DrawCall call;
                call.Pipeline.VertexShader = { 1 };
                call.Pipeline.FragmentShader = { 2 };
                const graphics::View view = { 1, { 64, 32 } };
                renderer.BeginPass({ 1 }, { 2 }, view.Size, false);
                const auto collect = [&]
                {
                    batch.Begin({}, 1.f);
                    batch.CollectWorld(*list);
                    batch.CollectProps(*list);
                    batch.CollectParts(*list);
                };
                collect();
                RUNNER_CHECK(batch.Record(view, call) == 0);
                call.Textures[0].Texture = { 1 };
                collect();
                RUNNER_CHECK(batch.Record(view, call) == 5);
                prop->Object.Position[0] = 6;
                *index = -1;
                collect();
                RUNNER_CHECK(batch.Record(view, call) == 5);
                prop->UseRoot = 1;
                list->Marks[1].Tint = 42;
                collect();
                // Skip recording once and verify that the edit remains pending.
                collect();
                RUNNER_CHECK(batch.Record(view, call) == 5);
                batch.Begin({}, 1.f);
                RUNNER_CHECK(batch.Record(view, call) == 0);
                renderer.Present({ 1 }, view.Size, render::Format::BGRA8);
                renderer.Finish();
                RUNNER_CHECK(log.Quads == 1);
                RUNNER_CHECK(log.Offsets == std::vector<std::size_t>({ 0, 2048 * 32, 3200 * 32, 32 }));
                RUNNER_CHECK(log.Sizes == std::vector<std::size_t>({ 96, 32, 32, 32 }));
                const std::vector<std::array<float, 2>> expected = { { 5, 8 }, { 6, 6 }, { 6, 10 } };
                RUNNER_CHECK(log.Translations == expected);
            }
        });
    }
}
