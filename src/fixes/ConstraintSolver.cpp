#include <foundry/fixes/ConstraintSolver.hpp>

#include <foundry/fixes/ContactPreparation.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

#include <cstring>

namespace foundry::fixes
{
    namespace
    {
        /// Replaces the contact list walk so the title crosses the host boundary only once.
        ///
        /// @param original Original list walker for an incompatible contact table.
        /// @param world World in ECX at 0x75650.
        /// @note The title reuses the contact buffer for output. Finish reading each row before replacing it.
        void PrepareContacts(GOriginal<black::PhysicsWorld::Solve>& original, GPointer<black::PhysicsWorld> world)
        {
            if (world->ContactStride != sizeof(black::ContactConstraint) || world->ContactCount > world->ContactCapacity)
            {
                return original(world);
            }
            const auto count = world->ContactCount;
            auto* const contacts = world->Contacts.Get();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto& contact = contacts[i];
                const auto row = PrepareContact(contact, *contact.A, *contact.B);
                std::memcpy(static_cast<void*>(contacts + i), &row, sizeof(row));
            }
        }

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
        if (!PhysicsWorld::PrepareContacts || !PhysicsWorld::SolveContacts || !PhysicsWorld::SolveJoints || !PhysicsWorld::SolveCombined)
        {
            Logger::Warn("physics: constraint solver signatures missing, using title code");
            return;
        }
        hooks.HookFunction(PhysicsWorld::PrepareContacts, &PrepareContacts);
        hooks.HookFunction(PhysicsWorld::SolveContacts, &Solve<true, false>);
        hooks.HookFunction(PhysicsWorld::SolveJoints, &Solve<false, true>);
        hooks.HookFunction(PhysicsWorld::SolveCombined, &Solve<true, true>);
    }
}
