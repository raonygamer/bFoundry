#include "Check.hpp"

#include <foundry/black/Display.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/display/MeshCache.hpp>
#include <foundry/display/MeshRenderer.hpp>
#include <foundry/display/ScenePrograms.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Observe actual scene submission order after playback has expanded instance commands.
        struct ListRecorder final : render::NullRenderer
        {
            render::Capabilities Features = { .MaxTargetSize = 4096, .Buffers = true, .MaxVertexStorageBytes = 65536 }; ///< Sufficient for one palette and an attachment.
            std::vector<render::ShaderHandle> Programs;                                                                 ///< One entry per submitted mesh.

            /// @return Supported scene features.
            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            /// @param draw Material and stream layout selected for this entry.
            void Draw(const render::PassInfo&, const render::DrawCall& draw, const render::IndexedBatch&) override
            {
                Programs.push_back(draw.Pipeline.VertexShader);
            }
        };

        /// The viewmodel can acquire a rigid suppressor without replacing the animated meshes.
        const TestCase MixedList("First-person material dispatch preserves rigid attachments and skinned order", []
        {
            struct Fixture
            {
                black::DrawTexture Image;
                black::DrawStrip Strip;
                std::array<std::uint16_t, 3> Indices;
                std::array<black::DrawMesh, 2> Meshes;
                black::DrawTransform Parent;
                black::SkinMaterial Skin;
                black::SurfaceMaterial Rigid;
                std::uint32_t Remap;
                std::array<black::DrawEntry, 3> Entries;
                std::array<black::SkinVertex, 3> Animated;
                std::array<black::SurfaceVertex, 3> Attachment;
                alignas(256) std::array<std::byte, 256> Pixels;
            };
            static_assert(sizeof(Fixture) <= 4096);
            bjit::guest::Machine machine;
            constexpr auto Base = support::MemoryWatch::PhysicalWindow;
            constexpr auto Size = support::MemoryWatch::PhysicalSize;
            if (machine.ReserveMemory(Base, Base + Size, Size) != Base || !machine.CommitMemory(Base, 4096))
            {
                RUNNER_CHECK(false);
                return;
            }
            auto& fixture = *GPointer<Fixture>(Base);
            const auto image = GPointer<black::DrawTexture>::Of(&fixture.Image);
            image->Header.Common = d3d::layout::Texture::TypeTexture;
            image->Header.Format = 0x02220C20;
            image->Header.Data = offsetof(Fixture, Pixels);
            const auto strip = GPointer<black::DrawStrip>::Of(&fixture.Strip);
            strip->Primitive = 6;
            strip->Count = 3;
            fixture.Indices = { 0, 1, 2 };
            strip->Indices = GPointer<const std::uint16_t>::Of(fixture.Indices.data());
            const auto meshes = GPointer<black::DrawMesh>::Of(fixture.Meshes.data());
            meshes[0].Strips = strip;
            meshes[0].Count = 1;
            meshes[0].VertexOffset = offsetof(Fixture, Animated);
            meshes[0].Stride = sizeof(black::SkinVertex);
            meshes[1] = meshes[0];
            meshes[1].VertexOffset = offsetof(Fixture, Attachment);
            meshes[1].Stride = sizeof(black::SurfaceVertex);
            const auto parent = GPointer<black::DrawTransform>::Of(&fixture.Parent);
            parent->Rows[0][0] = parent->Rows[1][1] = parent->Rows[2][2] = 1;
            const auto skin = GPointer<black::SkinMaterial>::Of(&fixture.Skin);
            skin->Header.Kind = 7;
            skin->Base = image;
            skin->Skeleton = parent;
            skin->InverseBind = parent;
            skin->Remap = GPointer<const std::uint32_t>::Of(&fixture.Remap);
            skin->Joints = 1;
            const auto rigid = GPointer<black::SurfaceMaterial>::Of(&fixture.Rigid);
            rigid->Header.Kind = 4;
            rigid->Base = image;
            auto display = std::make_unique<black::Display>();
            auto& list = display->Viewmodel;
            list.Index = 5;
            list.Entries = GPointer<black::DrawEntry>::Of(fixture.Entries.data());
            list.Capacity = 3;
            list.Entries[0] = { meshes, parent, skin.As<const black::DrawMaterial>() };
            list.Entries[1] = { meshes + 1, parent, rigid.As<const black::DrawMaterial>() };
            list.Entries[2] = list.Entries[0];
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<ListRecorder>();
                const auto& log = *backend;
                render::Renderer renderer(std::move(backend), threaded);
                graphics::Composition scene(renderer, 8);
                support::MemoryWatch watch;
                display::MaterialImages images(renderer, watch);
                display::MeshCache cache(renderer, watch);
                display::ScenePrograms programs(renderer, FOUNDRY_TEST_SHADERS, scene.GetMeshPrograms());
                const graphics::LinearFog fog;
                display::MeshRenderer geometry(renderer, scene, images, cache, programs, fog);
                std::uint64_t frame = 0;
                for (const auto count : { 1u, 3u, 1u })
                {
                    list.Count = count;
                    renderer.BeginPass({ 1 }, { 2 }, { 64, 64 }, false);
                    geometry.RenderView(++frame, { 64, 64 }, *display, graphics::Viewmodel);
                    renderer.Present({ 1 }, { 64, 64 }, render::Format::BGRA8);
                }
                renderer.Finish();
                const auto weapon = programs.WeaponDraw.Pipeline.VertexShader;
                const auto attachment = programs.Reflective.Pipeline.VertexShader;
                RUNNER_CHECK(weapon && attachment && weapon != attachment);
                const std::vector expected = { weapon, weapon, attachment, weapon, weapon };
                RUNNER_CHECK(log.Programs == expected);
            }
        });
    }
}
