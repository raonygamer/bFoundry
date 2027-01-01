#include <foundry/black/Muzzle.hpp>

#include <runner/tests/Suite.hpp>

namespace
{
    using namespace black;
    using runner::tests::Suite;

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
}
