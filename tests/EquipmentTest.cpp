#include <foundry/black/Muzzle.hpp>
#include <foundry/black/PickupModel.hpp>

#include <runner/tests/Suite.hpp>

#include <cstring>

namespace
{
    using namespace black;
    using runner::tests::Suite;

    /// Names in the geometry and texture dictionaries use different cases and unrelated ordinals.
    void Names()
    {
        PickupTexture resource = {};
        resource.Header = { 0x40001, 0x1800, 0, 0x7710E29, 0 };
        std::memcpy(resource.Name.data(), "bg1_ak1_lod", sizeof("bg1_ak1_lod"));
        constexpr auto Key = *ResourceKey::Encode("BG1_AK1_LOD");
        RUNNER_CHECK(resource.Matches(Key));
        RUNNER_CHECK(!resource.Matches(*ResourceKey::Encode("BG1_AK1")));
        RUNNER_CHECK(!resource.Matches(*ResourceKey::Encode("BG1_GK1_LOD")));
        resource.Header.Data = 0;
        RUNNER_CHECK(!resource.Matches(Key));
        resource.Header.Data = 0x1800;
        resource.Header.Common = 0x50001;
        RUNNER_CHECK(!resource.Matches(Key));
        resource.Header.Common = 0x40001;
        resource.Name.fill('_');
        RUNNER_CHECK(!resource.Matches(Key));
    }

    /// Missing runs can be repaired without replacing a binding supplied by the title or a mod.
    void Materials()
    {
        PickupMaterial material = {};
        const GPointer<const PickupTexture> candidate(0x81230100);
        material.Type = 7;
        material.BindMissing(candidate);
        RUNNER_CHECK(!material.Diffuse);
        material.Type = 4;
        material.BindMissing(candidate);
        RUNNER_CHECK(material.Diffuse.GetAddress() == candidate.GetAddress());
        material.BindMissing(candidate + 1);
        RUNNER_CHECK(material.Diffuse.GetAddress() == candidate.GetAddress());
    }

    /// A negative locator denotes a missing attachment, even with a valid table.
    void Sockets()
    {
        SocketTable table = { 3, GPointer<const SkeletonSocket>(0x20000) };
        RUNNER_CHECK(!table.Get(-1) && !table.Get(3));
        RUNNER_CHECK(table.Get(0) == table.Sockets);
        RUNNER_CHECK(table.Get(2).GetAddress() == 0x20060);
        table.Count = -1;
        RUNNER_CHECK(!table.Get(0));
        table.Count = 1;
        table.Sockets = nullptr;
        RUNNER_CHECK(!table.Get(0));
        const WeaponRig rig = {};
        RUNNER_CHECK(!rig.GetSocket(nullptr));
        RUNNER_CHECK(!rig.GetSocket(GPointer<const WeaponFrame>(0x30000)));
    }

    const Suite Locations(BRUNNER_TEST_NAME, "model-sockets", Sockets); ///< Hierarchy socket lookup.
    const Suite Matching(BRUNNER_TEST_NAME, "texture-name", Names);     ///< Named diffuse matching.
    const Suite Binding(BRUNNER_TEST_NAME, "missing-only", Materials);  ///< Non-destructive resolution.
}
