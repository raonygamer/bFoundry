#include "Check.hpp"

#include <foundry/black/Character.hpp>
#include <foundry/black/Muzzle.hpp>
#include <foundry/display/CasingBatch.hpp>
#include <foundry/host/support/MemoryWatch.hpp>

#include <cmath>

namespace foundry::host::tests
{
    namespace
    {
        /// Check both pool layouts, including release from a moving socket.
        const TestCase CasingBatch("Ejected cartridges transition from weapon to world and settled poses", []
        {
            struct Fixture
            {
                black::CasingList Pool;
                black::CasingModel Model;
                black::CasingModel::Offsets Offsets;
                black::DrawMaterial Surface;
                black::Character Owner;
                black::WeaponRig Rig;
                black::WeaponBones Bones;
                black::WeaponFrame Frame;
                black::DrawMesh Mesh;
            };
            static_assert(sizeof(Fixture) <= 32768);
            bjit::guest::Machine machine;
            constexpr auto Base = support::MemoryWatch::PhysicalWindow;
            constexpr auto Size = support::MemoryWatch::PhysicalSize;
            if (machine.ReserveMemory(Base, Base + Size, Size) != Base || !machine.CommitMemory(Base, 32768))
            {
                RUNNER_CHECK(false);
                return;
            }
            auto& fixture = *GPointer<Fixture>(Base);
            const auto pool = GPointer<black::CasingList>::Of(&fixture.Pool);
            const auto model = GPointer<black::CasingModel>::Of(&fixture.Model);
            const auto offsets = GPointer<black::CasingModel::Offsets>::Of(&fixture.Offsets);
            const auto surface = GPointer<black::DrawMaterial>::Of(&fixture.Surface);
            const auto owner = GPointer<black::Character>::Of(&fixture.Owner);
            const auto rig = GPointer<black::WeaponRig>::Of(&fixture.Rig);
            const auto bones = GPointer<black::WeaponBones>::Of(&fixture.Bones);
            const auto frame = GPointer<black::WeaponFrame>::Of(&fixture.Frame);
            model->Mesh = GPointer<const black::DrawMesh>::Of(&fixture.Mesh);
            model->Selection = offsets;
            offsets->Material = -8;
            model->Materials = surface.As<const std::byte>() + 8;
            surface->Kind = 4;
            pool->Models[0] = pool->Models[3] = model;
            auto& slot = pool->Slots[2];
            slot.Active = 1;
            slot.Owner = owner;
            slot.Pose.Rows[3] = { 1, 2, 3 };
            owner->Rig = rig;
            rig->Bones = bones;
            rig->Weapon = frame;
            frame->World = { { 0, 0, -1 }, { 0, 1 }, { 1 }, { 9, 8, 7 } };
            auto& group = pool->Groups[3];
            group.Active = 1;
            group.Counts[1] = 1;
            group.Items[1][0].Position = { 4, 3, 2 };
            group.Items[1][0].Angle = 90.f;
            std::vector<display::CasingDraw> draws;
            const auto lighting = GPointer<const black::DrawLighting>::Of(&owner->Lighting);
            display::CollectCasings(draws, *pool, lighting);
            RUNNER_CHECK(draws.size() == 1);
            const auto id = draws.at(0).Slot;
            RUNNER_CHECK(draws.at(0).Entry.Auxiliary == lighting && draws.at(0).Entry.Material.GetAddress() == surface.GetAddress());
            RUNNER_CHECK(draws.at(0).Pose.Rows[3] == 12 && draws.at(0).Pose.Rows[7] == 10 && draws.at(0).Pose.Rows[11] == 6);
            slot.Owner = nullptr;
            group.Visible = 1;
            display::CollectCasings(draws, *pool, lighting);
            RUNNER_CHECK(draws.size() == 2 && draws.at(0).Slot == id && draws.at(1).Slot != id);
            RUNNER_CHECK(draws.at(0).Pose.Rows[3] == 1 && draws.at(0).Pose.Rows[11] == 3);
            RUNNER_CHECK(!draws.at(1).Entry.Auxiliary && draws.at(1).Pose.Rows[3] == 4);
            RUNNER_CHECK(std::abs(draws.at(1).Pose.Rows[2] - 1) < 0.00001f && std::abs(draws.at(1).Pose.Rows[8] + 1) < 0.00001f);
            slot.Active = 0;
            group.Counts[1] = 255;
            display::CollectCasings(draws, *pool, lighting);
            RUNNER_CHECK(draws.size() == 32);
            group.Active = 0;
            display::CollectCasings(draws, *pool, lighting);
            RUNNER_CHECK(draws.empty());
        });
    }
}
