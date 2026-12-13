#include <foundry/fixes/ConstraintSolver.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

namespace foundry::fixes
{
    namespace
    {
        /// Runs only the pools selected by the title's dispatch, including for direct calls to one loop.
        ///
        /// @tparam Contacts Whether to visit contact rows.
        /// @tparam Joints Whether to visit joint rows.
        /// @param original Guest fallback for a world with a different row layout.
        /// @param world World passed in ECX at 0x7567D, 0x75686 or 0x7568F.
        template <bool Contacts, bool Joints>
        void Solve(GOriginal<black::PhysicsWorld::Solve>& original, GPointer<black::PhysicsWorld> world)
        {
            using namespace black;
            std::span<ContactConstraint> contacts;
            std::span<JointConstraint> joints;
            if constexpr (Contacts)
            {
                if (world->ContactStride != sizeof(ContactConstraint) || world->ContactCount > world->ContactCapacity)
                {
                    return original(world);
                }
                contacts = { world->Contacts.As<ContactConstraint>().Get(), world->ContactCount };
            }
            if constexpr (Joints)
            {
                if (world->JointStride != sizeof(JointConstraint) || world->ActiveJoints > world->JointCount)
                {
                    return original(world);
                }
                joints = { world->PreparedJoints.Get(), world->ActiveJoints };
            }
            SolveConstraints(world->Responses.Get(), contacts, joints, world->Iterations);
        }
    }

    void InstallConstraintSolver(HookGroup& hooks)
    {
        using black::PhysicsWorld;
        if (!PhysicsWorld::SolveContacts || !PhysicsWorld::SolveJoints || !PhysicsWorld::SolveCombined)
        {
            Logger::Warn("physics: constraint solver signatures missing, using title code");
            return;
        }
        hooks.HookFunction(PhysicsWorld::SolveContacts, &Solve<true, false>);
        hooks.HookFunction(PhysicsWorld::SolveJoints, &Solve<false, true>);
        hooks.HookFunction(PhysicsWorld::SolveCombined, &Solve<true, true>);
    }
}
