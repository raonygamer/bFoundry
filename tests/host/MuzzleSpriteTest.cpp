#include "Check.hpp"

#include <foundry/black/Muzzle.hpp>
#include <foundry/display/MuzzleSprite.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Capture the final flash parameters after playback has consumed its copy.
        struct FlashRecorder final : render::NullRenderer
        {
            std::vector<std::array<float, 32>> Pages; ///< Projection, origin, basis and tint.

            void Draw(const render::PassInfo&, const render::DrawCall& call, const render::IndexedBatch&) override
            {
                if (call.Count != 4 || call.Pipeline.PrimitiveTopology != render::Topology::TriangleStrip ||
                    !call.State.DepthTest || call.State.DepthWrite || !call.Pipeline.Blend.Enable ||
                    call.Pipeline.Blend.SourceColor != render::BlendFactor::SourceAlpha || call.Pipeline.Blend.DestinationColor != render::BlendFactor::One ||
                    !call.Textures[0].Texture || call.VertexUniforms.Bytes.size() != sizeof(Pages.front()))
                    return;
                std::memcpy(Pages.emplace_back().data(), call.VertexUniforms.Bytes.data(), sizeof(Pages.front()));
            }
        };

        /// Compare the two rolled axes to the stage-one transform at USA 0x16B499.
        const TestCase MuzzleSprite("First-person flashes retain socket pose and stage across playback", []
        {
            struct Fixture
            {
                black::DrawTexture Image;
                black::WeaponRig Rig;
                black::WeaponBones Bones;
                black::WeaponFrame Frame;
                black::WeaponDefinition Definition;
                black::MuzzleProfile Profile;
                black::WeaponInstance Weapon;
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
            const auto rig = GPointer<black::WeaponRig>::Of(&fixture.Rig);
            const auto bones = GPointer<black::WeaponBones>::Of(&fixture.Bones);
            const auto frame = GPointer<black::WeaponFrame>::Of(&fixture.Frame);
            const auto definition = GPointer<black::WeaponDefinition>::Of(&fixture.Definition);
            const auto profile = GPointer<black::MuzzleProfile>::Of(&fixture.Profile);
            const auto weapon = GPointer<black::WeaponInstance>::Of(&fixture.Weapon);
            black::Character player = {};
            player.Rig = rig;
            player.Carried.Weapon = weapon;
            rig->Bones = bones;
            rig->Muzzle = frame;
            definition->Flash = profile;
            profile->Textures[0] = image;
            profile->Textures[2] = image;
            profile->Tint = 0xFF804020;
            profile->Alpha = { 120, 50, 0 };
            profile->Size = { 1.2f, 0.5f, 0.2f };
            profile->SuppressorOffset = 0.2f;
            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<FlashRecorder>();
                const auto& log = *device;
                render::Renderer renderer(std::move(device), threaded);
                support::MemoryWatch watch;
                display::MaterialImages images(renderer, watch);
                render::DrawCall call;
                call.Pipeline.VertexShader = { 1 };
                call.Pipeline.FragmentShader = { 2 };
                call.Pipeline.PrimitiveTopology = render::Topology::TriangleStrip;
                call.State.DepthTest = true;
                black::MuzzleFlash flash = {};
                flash.Angle = 61.31026f;
                flash.Definition = definition;
                weapon->Suppressed = 0;
                frame->World = { { 0.38279f, 0.01222f, 0.9237f }, { 0.04957f, 0.99827f, -0.03347f }, { -0.92246f, 0.05847f, 0.38143f }, { -72.82045f, -2.30558f, 34.00225f } };
                renderer.BeginPass({ 1 }, { 2 }, { 64, 64 }, false);
                const auto record = [&]
                {
                    return display::RecordMuzzleFlash(renderer, images, flash, player, { 1, { 64, 64 } }, call);
                };
                flash.Stage = 3;
                RUNNER_CHECK(!record());
                flash.Stage = 2;
                RUNNER_CHECK(!record());
                flash.Stage = 1;
                flash.Variant = 3;
                RUNNER_CHECK(!record());
                flash.Variant = 1;
                RUNNER_CHECK(!record());
                flash.Variant = 2;
                RUNNER_CHECK(record());
                flash.Stage = 0;
                weapon->Suppressed = 1;
                RUNNER_CHECK(record());
                frame->World = {};
                renderer.Present({ 1 }, { 64, 64 }, render::Format::BGRA8);
                renderer.Finish();
                RUNNER_CHECK(log.Pages.size() == 2);
                const auto& first = log.Pages.at(0);
                RUNNER_CHECK(first[16] == -72.82045f && first[19] == 1.f);
                RUNNER_CHECK(std::abs(first[20] - 0.02272f) < 0.00001f && std::abs(first[21] - 0.08816f) < 0.00001f && std::abs(first[22] - 0.04141f) < 0.00001f);
                RUNNER_CHECK(std::abs(first[24] + 0.03120f) < 0.00001f && std::abs(first[25] - 0.04685f) < 0.00001f && std::abs(first[26] + 0.08264f) < 0.00001f);
                RUNNER_CHECK(first[28] == 128.f / 255.f && first[30] == 32.f / 255.f && first[31] == 50.f / 255.f);
                RUNNER_CHECK(std::abs(log.Pages.at(1)[16] + 73.00494f) < 0.00002f && log.Pages.at(1)[31] == 120.f / 255.f);
            }
        });
    }
}
