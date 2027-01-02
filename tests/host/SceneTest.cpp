#include "Check.hpp"

#include <foundry/graphics/Mesh.hpp>
#include <foundry/graphics/Scene.hpp>
#include <foundry/host/render/Renderer.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Playback snapshots for an instance batch.
        struct Submission
        {
            render::ShaderHandle Vertex;                   ///< Selected shader.
            bool Blend = false;                            ///< Blend enable for the section.
            bool DepthWrite = false;                       ///< Depth write for the section.
            std::vector<std::byte> Fragment;               ///< Copied material block.
            graphics::Projection Previous;                 ///< Previous view projection read by the shader.
            std::vector<graphics::InstanceData> Instances; ///< Addressed prefix of the uniform block.
            std::vector<render::DrawBounds> Bounds;        ///< Copied visibility inputs.
            std::vector<render::IndexedDraw> Draws;        ///< Consecutive sections as issued.
        };

        /// Copies the data read by the shader without depending on a graphics device.
        struct SceneRecorder final : render::NullRenderer
        {
            render::Capabilities Features{ .Buffers = true, .MaxVertexStorageBytes = 65536 }; ///< Bounded storage for the test scene.
            std::vector<Submission> Batches;                                                  ///< Commands in submission order.
            std::vector<std::size_t> Sizes;                                                   ///< Table sizes allocated as history demand changes.
            std::vector<std::size_t> Offsets;                                                 ///< Byte offsets of changed ranges.
            std::vector<std::vector<graphics::Affine>> Uploads;                               ///< Pose snapshots of the changed ranges.

            /// @return Limits of this recorder.
            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            /// @param size Requested capacity in bytes.
            /// @param usage Type of the recorded allocation.
            void CreateBuffer(render::BufferHandle, std::size_t size, render::BufferUsage usage) override
            {
                if (usage == render::BufferUsage::VertexStorage)
                    Sizes.push_back(size);
            }

            /// @param offset Byte offset into the shader table.
            /// @param bytes Consecutive matrices in one bank.
            void UpdateBuffer(render::BufferHandle, std::size_t offset, std::span<const std::byte> bytes) override
            {
                Offsets.push_back(offset);
                auto& upload = Uploads.emplace_back(bytes.size() / sizeof(graphics::Affine));
                std::memcpy(upload.data(), bytes.data(), upload.size() * sizeof(graphics::Affine));
            }

            /// @param call Scene constants and bindings.
            /// @param indexed Instanced sections in this batch.
            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch& indexed) override
            {
                const auto bytes = call.VertexUniforms.Bytes;
                if (!call.VertexStorage || bytes.size() < offsetof(graphics::SceneUniforms, Instances))
                    return;
                auto& snapshot = Batches.emplace_back();
                snapshot.Vertex = call.Pipeline.VertexShader;
                snapshot.Blend = call.Pipeline.Blend.Enable;
                snapshot.DepthWrite = call.State.DepthWrite;
                const auto fragment = call.FragmentUniforms.Bytes;
                snapshot.Fragment.assign(fragment.begin(), fragment.end());
                std::memcpy(&snapshot.Previous, bytes.data() + offsetof(graphics::SceneUniforms, PreviousClip), sizeof(snapshot.Previous));
                const auto refs = bytes.subspan(offsetof(graphics::SceneUniforms, Instances));
                snapshot.Instances.resize(refs.size() / sizeof(graphics::InstanceData));
                std::memcpy(snapshot.Instances.data(), refs.data(), snapshot.Instances.size() * sizeof(graphics::InstanceData));
                snapshot.Draws.assign(indexed.Ranges.begin(), indexed.Ranges.end());
                snapshot.Bounds.assign(indexed.Bounds.begin(), indexed.Bounds.end());
            }
        };

        /// Every material takes fog from the sealed view and replaces the previous producer's state.
        const TestCase MeshRecording("Shared materials across scene producers", []
        {
            using namespace graphics;
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<SceneRecorder>();
                const auto* log = backend.get();
                render::Renderer renderer(std::move(backend), threaded);
                MeshPrograms programs;
                Scene scene(renderer, 8, programs);
                Provider title(scene);
                Provider extension(scene);
                Affine bone;
                const Section rigid[] = { { title.Spawn({}).value(), 3 } };
                const Section animated[] = { { extension.Spawn({ .Skin = std::span(&bone, 1) }).value(), 3 } };
                View view{ 1, { 64, 64 } };
                view.Fog.Opacity = 0.75f;
                const MeshBuffers mesh{ { { 4 } }, { 5 } };
                MeshMaterial material;
                material.Base.Texture = { 6 };
                RUNNER_CHECK(title.DrawMesh(0, mesh, material, rigid).error() == Error::WrongPhase);
                RUNNER_CHECK(scene.Seal(std::span(&view, 1), false));
                renderer.BeginPass({ 1 }, { 2 }, view.Size, false);
                RUNNER_CHECK(title.DrawMesh(1, mesh, material, rigid).error() == Error::InvalidView);
                RUNNER_CHECK(title.DrawMesh(0, mesh, material, rigid).error() == Error::Unsupported);
                std::uint32_t id = 0;
                for (auto* program : { &programs.Surface, &programs.World, &programs.Character, &programs.Color })
                {
                    program->Pipeline.VertexShader = { ++id };
                    program->Pipeline.FragmentShader = { 5 };
                }
                RUNNER_CHECK(title.DrawMesh(0, mesh, {}, rigid).error() == Error::InvalidBatch);
                material.State = { MeshBlend::Alpha, false, true };
                RUNNER_CHECK(title.DrawMesh(0, mesh, material, rigid));
                material.State = {};
                material.Mode = Shading::Lightmap;
                RUNNER_CHECK(title.DrawMesh(0, mesh, material, rigid).error() == Error::InvalidBatch);
                material.Light.Texture = { 7 };
                RUNNER_CHECK(title.DrawMesh(0, mesh, material, rigid));
                material.Mode = Shading::Skinned;
                RUNNER_CHECK(extension.DrawMesh(0, mesh, material, animated));
                material.Mode = Shading::VertexColor;
                RUNNER_CHECK(title.DrawMesh(0, mesh, material, rigid));
                material.Mode = Shading::Diffuse;
                RUNNER_CHECK(extension.DrawMesh(0, mesh, material, animated));
                renderer.Present({ 1 }, view.Size, render::Format::BGRA8);
                scene.EndFrame();
                renderer.Finish();
                constexpr std::size_t BlockSizes[] = { 96, 36, 112, 36, 96 };
                RUNNER_CHECK(log->Batches.size() == std::size(BlockSizes));
                for (std::size_t i = 0; i < std::size(BlockSizes); ++i)
                {
                    const auto& batch = log->Batches[i];
                    RUNNER_CHECK(batch.Vertex.Value == i % 4 + 1);
                    RUNNER_CHECK(batch.Blend == (i == 0));
                    RUNNER_CHECK(batch.DepthWrite == (i != 0));
                    RUNNER_CHECK(batch.Fragment.size() == BlockSizes[i]);
                    RUNNER_CHECK(std::memcmp(batch.Fragment.data(), &view.Fog, sizeof(view.Fog)) == 0);
                }
            }
        });

        /// Coalesced edits, consecutive views and multiple passes resolve the last rendered pose.
        const TestCase SceneHistory("Scene history follows rendered poses and individual views", []
        {
            using namespace graphics;
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<SceneRecorder>();
                const auto* log = backend.get();
                render::Renderer renderer(std::move(backend), threaded);
                Scene scene(renderer, 8);
                Provider title(scene);
                Affine skin[2];
                Pose pose{ .Skin = skin };
                const auto actor = title.Spawn(pose).value();
                const auto prop = title.Spawn({}).value();
                const Section list[] = { { actor, 6 }, { prop, 6 }, { actor, 3, 6, -2 }, { prop, 6 } };
                View views[] = { { 1, { 64, 64 } }, { 2, { 32, 32 } } };
                const auto frame = [&](bool history, bool second)
                {
                    RUNNER_CHECK(scene.Seal(views, history));
                    RUNNER_CHECK(!scene.Seal(views, history));
                    RUNNER_CHECK(!title.Update(actor, pose));
                    RUNNER_CHECK(!title.Destroy(actor));
                    RUNNER_CHECK(!title.Spawn({}));
                    renderer.BeginPass({ 1 }, {}, { 64, 64 }, false);
                    RUNNER_CHECK(title.Draw(0, {}, { 1 }, list));
                    if (second)
                        RUNNER_CHECK(title.Draw(1, {}, { 1 }, list));
                    renderer.Present({ 1 }, { 64, 64 }, render::Format::BGRA8);
                    scene.EndFrame();
                    renderer.Finish();
                };
                frame(true, true);
                RUNNER_CHECK(log->Sizes.at(0) == 16 * sizeof(Affine));
                RUNNER_CHECK(log->Uploads.size() == 1 && log->Uploads.at(0).size() == 4);
                const auto& first = log->Batches.at(0);
                RUNNER_CHECK(first.Instances.size() == 4 && first.Draws.size() == 3);
                RUNNER_CHECK(first.Instances.at(0).Joints == 2 && !first.Instances.at(0).History);
                RUNNER_CHECK(first.Draws.at(0).InstanceCount == 2 && first.Draws.at(1).FirstInstance == 2);
                RUNNER_CHECK(first.Draws.at(1).VertexOffset == -2 && first.Draws.at(2).FirstInstance == 3);
                pose.World.Rows[3] = 2;
                RUNNER_CHECK(title.Update(actor, pose));
                pose.World.Rows[3] = 5;
                skin[1].Rows[3] = 7;
                RUNNER_CHECK(title.Update(actor, pose));
                skin[1].Rows[3] = 9;
                views[0].Clip[12] = 2;
                frame(true, false);
                RUNNER_CHECK(log->Uploads.size() == 2 && log->Offsets.at(1) == 8 * sizeof(Affine));
                RUNNER_CHECK(log->Uploads.at(1).size() == 3 && log->Uploads.at(1).front().Rows[3] == 5);
                RUNNER_CHECK(log->Uploads.at(1).back().Rows[3] == 7);
                const auto moved = log->Batches.back().Instances.at(0);
                RUNNER_CHECK(moved.History && moved.Current == 8 && moved.Previous == 0);
                RUNNER_CHECK(log->Batches.back().Instances.at(2).Previous == 0);
                RUNNER_CHECK(log->Batches.back().Previous[12] == 0);
                skin[1].Rows[3] = 7;
                RUNNER_CHECK(title.Update(actor, pose));
                RUNNER_CHECK(title.Update(prop, {}));
                frame(true, true);
                RUNNER_CHECK(log->Uploads.size() == 2);
                const auto still = log->Batches.at(3).Instances.at(0);
                RUNNER_CHECK(still.History && still.Previous == 8 && still.Current == 8);
                RUNNER_CHECK(log->Batches.at(3).Previous[12] == 2);
                RUNNER_CHECK(!log->Batches.at(4).Instances.at(0).History);
                pose.Teleport = true;
                RUNNER_CHECK(title.Update(actor, pose));
                pose.Teleport = false;
                RUNNER_CHECK(title.Update(actor, pose));
                views[1].Cut = true;
                frame(true, true);
                RUNNER_CHECK(!log->Batches.at(5).Instances.at(0).History);
                RUNNER_CHECK(log->Batches.at(5).Instances.at(1).History);
                RUNNER_CHECK(!log->Batches.at(6).Instances.at(1).History);
                views[0].Size.Height = 32;
                frame(true, false);
                RUNNER_CHECK(!log->Batches.back().Instances.at(1).History);
                frame(false, false);
                RUNNER_CHECK(log->Sizes.at(1) == 8 * sizeof(Affine));
                RUNNER_CHECK(!log->Batches.back().Instances.at(0).History);
                frame(true, false);
                RUNNER_CHECK(!log->Batches.back().Instances.at(1).History);
            }
        });

        /// No table is required until a provider contributes instances.
        const TestCase EmptyHistory("Empty views defer motion storage until the first instance", []
        {
            using namespace graphics;
            auto backend = std::make_unique<SceneRecorder>();
            auto* log = backend.get();
            render::Renderer renderer(std::move(backend), false);
            Scene scene(renderer, 8);
            Provider owner(scene);
            const View views[] = { { 1, { 32, 32 } } };
            RUNNER_CHECK(scene.Seal(views, true));
            scene.EndFrame();
            RUNNER_CHECK(log->Sizes.empty());
            RUNNER_CHECK(owner.Spawn({}));
            RUNNER_CHECK(scene.Seal(views, true));
            scene.EndFrame();
            RUNNER_CHECK(log->Sizes.at(0) == 16 * sizeof(Affine));
            RUNNER_CHECK(log->Uploads.size() == 1 && log->Uploads.at(0).size() == 1);
        });

        /// Playback must take no references to provider scratch, even when page and camera boundaries overlap.
        const TestCase InstancePacking("Playback assembles per-view constants and preserves bounded section identity", []
        {
            using namespace graphics;
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<SceneRecorder>();
                const auto* log = backend.get();
                render::Renderer renderer(std::move(backend), threaded);
                Scene scene(renderer, 4);
                Provider provider(scene);
                const auto a = provider.Spawn({}).value();
                const auto b = provider.Spawn({}).value();
                View views[] = { { 1, { 64, 64 } }, { 2, { 32, 32 } } };
                views[1].Clip[12] = 7.f;
                std::vector<Section> sections(513, { a, 6, 2, -1 });
                std::vector<render::DrawBounds> spheres(513);
                spheres.front().Radius = 3.f;
                spheres.back().Radius = 5.f;
                RUNNER_CHECK(scene.Seal(views, false));
                renderer.BeginPass({ 1 }, {}, { 64, 64 }, false);
                RUNNER_CHECK(provider.Draw(1, {}, { 1 }, sections, spheres));
                spheres.clear();
                sections.assign(3, { b, 3 });
                RUNNER_CHECK(provider.Draw(0, {}, { 1 }, sections));
                sections[0].Object = a;
                RUNNER_CHECK(provider.Draw(0, {}, { 1 }, sections));
                scene.EndFrame();
                RUNNER_CHECK(provider.Destroy(a) && provider.Destroy(b));
                renderer.Present({ 1 }, { 64, 64 }, render::Format::BGRA8);
                renderer.Finish();
                RUNNER_CHECK(log->Batches.size() == 4);
                const auto& first = log->Batches.at(0);
                const auto& next = log->Batches.at(1);
                RUNNER_CHECK(first.Draws.size() == 512 && first.Draws.back().FirstInstance == 511);
                RUNNER_CHECK(first.Bounds.size() == 512 && first.Bounds.front().Radius == 3.f);
                RUNNER_CHECK(next.Bounds.size() == 1 && next.Bounds.front().Radius == 5.f);
                RUNNER_CHECK(next.Draws.front().FirstInstance == 0 && next.Draws.front().VertexOffset == -1);
                RUNNER_CHECK(next.Previous[12] == 7.f && log->Batches.at(2).Previous[12] == 0.f);
                RUNNER_CHECK(log->Batches.at(2).Instances.front().Current == b.Slot);
                RUNNER_CHECK(log->Batches.back().Instances.front().Current == a.Slot);
                RUNNER_CHECK(log->Batches.back().Draws.size() == 1 && log->Batches.back().Draws.front().InstanceCount == 3);
            }
        });

        /// Validate ownership across unload and slot reuse, including a rejected list beyond a page boundary.
        const TestCase SceneLifetime("Scene instances are owner-bound and ordered lists split without partial rejection", []
        {
            using namespace graphics;
            auto backend = std::make_unique<SceneRecorder>();
            const auto* log = backend.get();
            render::Renderer renderer(std::move(backend), false);
            Scene scene(renderer, 4);
            Provider title(scene);
            const auto actor = title.Spawn({}).value();
            Instance stale;
            {
                Provider mod(scene);
                stale = mod.Spawn({}).value();
                RUNNER_CHECK(!mod.Destroy(actor) && !title.Update(stale, {}));
                const auto a = mod.Spawn({}).value();
                const auto b = mod.Spawn({}).value();
                RUNNER_CHECK(!title.Spawn({}));
                RUNNER_CHECK(mod.Destroy(b) && mod.Destroy(a));
            }
            Affine joints[2];
            const auto prop = title.Spawn({ .Skin = joints }).value();
            RUNNER_CHECK(stale.Slot == prop.Slot && stale.Generation != prop.Generation);
            RUNNER_CHECK(!title.Update(prop, {}));
            RUNNER_CHECK(!title.Destroy(stale));
            const View views[] = { { 1, { 1, 1 } }, { 1, { 1, 1 } } };
            RUNNER_CHECK(!scene.Seal(views, false));
            RUNNER_CHECK(scene.Seal(std::span(views).first(1), false));
            std::vector<Section> list(607, { actor, 3 });
            RUNNER_CHECK(!title.Draw(0, {}, { 1 }, list));
            renderer.BeginPass({ 1 }, {}, { 1, 1 }, false);
            list.back().Object = stale;
            RUNNER_CHECK(!title.Draw(0, {}, { 1 }, list));
            RUNNER_CHECK(log->Batches.empty());
            list.back().Object = prop;
            RUNNER_CHECK(!title.Draw(1, {}, { 1 }, list));
            RUNNER_CHECK(title.Draw(0, {}, { 1 }, list));
            RUNNER_CHECK(log->Batches.size() == 2);
            RUNNER_CHECK(log->Batches.at(0).Draws.at(0).InstanceCount == 512);
            RUNNER_CHECK(log->Batches.at(1).Draws.at(0).InstanceCount == 95);
            RUNNER_CHECK(log->Batches.at(1).Draws.at(0).FirstInstance == 0);
            RUNNER_CHECK(log->Batches.at(1).Instances.back().Joints == 2);
            renderer.Present({ 1 }, { 1, 1 }, render::Format::BGRA8);
            scene.EndFrame();
            RUNNER_CHECK(title.Destroy(actor) && title.Destroy(prop));
            Affine full[3];
            RUNNER_CHECK(title.Spawn({ .Skin = full }));
        });
    }
}
