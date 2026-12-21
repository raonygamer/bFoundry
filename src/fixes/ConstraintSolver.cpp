#include <foundry/fixes/ConstraintSolver.hpp>

#include <foundry/fixes/BodyIntegrator.hpp>
#include <foundry/fixes/ContactPreparation.hpp>
#include <foundry/fixes/JointPreparation.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

#include <cstring>
#include <vector>

namespace foundry::fixes
{
    namespace
    {
        /// Scratch for the active world's dense joint list on the title thread. The title
        /// prepares both pools and dispatches the solve consecutively at 0x75650–0x75696.
        struct PoseRows
        {
            const black::PhysicsWorld* Contacts = nullptr; ///< Owner of the split contact targets.
            const black::PhysicsWorld* Joints = nullptr;   ///< Owner of the active pose rows.
            std::vector<JointCorrection> Rows;             ///< Reused in active link order.
        };

        thread_local PoseRows Corrections; ///< One workspace per solver thread.

        /// @param world Owner of both prepared pools.
        /// @return Step in retail intervals only when both row formats support a split solve.
        std::optional<float> SplitStep(const black::PhysicsWorld& world)
        {
            if (!BodyIntegrator::HasFrameTime(world) || (world.JointCount && world.JointStride != sizeof(black::JointConstraint)) || (world.ContactCount && (world.ContactStride != sizeof(black::ContactConstraint) || world.ContactCount > world.ContactCapacity)))
                return std::nullopt;
            return BodyIntegrator::Current(world).Share;
        }

        /// Replaces the contact list walk so the title crosses the host boundary only once.
        ///
        /// @param original Original list walker for an incompatible contact table.
        /// @param world World in ECX at 0x75650.
        /// @note The title reuses the contact buffer for output. Finish reading each row before replacing it.
        void PrepareContacts(GOriginal<black::PhysicsWorld::Solve>& original, GPointer<black::PhysicsWorld> world)
        {
            Corrections.Contacts = nullptr;
            if (world->ContactStride != sizeof(black::ContactConstraint) || world->ContactCount > world->ContactCapacity)
            {
                return original(world);
            }
            const auto share = SplitStep(*world);
            if (share)
                Corrections.Contacts = world.Get();
            const auto count = world->ContactCount;
            auto* const contacts = world->Contacts.Get();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto& contact = contacts[i];
                const auto row = PrepareContact(contact, *contact.A, *contact.B, share, share && *share > 1.f ? world->GravityStep[1] : 0.f);
                std::memcpy(static_cast<void*>(contacts + i), &row, sizeof(row));
            }
        }

        /// Builds the dense joint pool, applying all step-dependent limits at the same frame share.
        ///
        /// @param original Guest walker for an incompatible row stride.
        /// @param world Solver state passed in ECX at 0x75657.
        /// @note 0x77593 includes each link with at least one active body, in list order.
        void PrepareJoints(GOriginal<black::PhysicsWorld::Solve>& original, GPointer<black::PhysicsWorld> world)
        {
            Corrections.Joints = nullptr;
            if (world->JointStride != sizeof(black::JointConstraint))
            {
                return original(world);
            }
            world->JointCounter = 0;
            world->ActiveJoints = 0;
            if (!world->JointCount)
            {
                return;
            }
            const auto share = SplitStep(*world);
            if (share)
            {
                Corrections.Joints = world.Get();
                Corrections.Rows.resize(world->JointCount);
            }
            auto* const rows = world->PreparedJoints.Get();
            for (auto link = world->Joints.Next; link && link.Get() != &world->Joints; link = link->Next)
            {
                const auto& a = *link->A;
                const auto& b = *link->B;
                if ((a.Flags | b.Flags) & 4)
                {
                    auto* const correction = share ? &Corrections.Rows[world->ActiveJoints] : nullptr;
                    const auto joint = JointCoordinates::Compute(a, b, *link->Frames, *link->Limits, share, correction);
                    joint.Write(rows[world->ActiveJoints++], a, b, link, link->Flags, correction);
                }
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
            const bool splitContacts = contacts.empty() || Corrections.Contacts == world.Get();
            const bool splitJoints = joints.empty() || (Corrections.Joints == world.Get() && Corrections.Rows.size() >= joints.size());
            if (splitContacts && splitJoints)
            {
                const auto corrections = std::span(Corrections.Rows).first(joints.size());
                SolveSplitConstraints(world->Responses.Get(), contacts, joints, corrections, world->Iterations);
                Corrections.Joints = nullptr;
                Corrections.Contacts = nullptr;
                return;
            }
            SolveConstraints(world->Responses.Get(), contacts, joints, world->Iterations);
        }
    }

    bool InstallConstraintSolver(HookGroup& hooks)
    {
        using black::PhysicsWorld;
        if (!PhysicsWorld::PrepareJoints || !PhysicsWorld::PrepareContacts || !PhysicsWorld::SolveContacts || !PhysicsWorld::SolveJoints || !PhysicsWorld::SolveCombined)
        {
            Logger::Warn("physics: constraint solver signatures missing, using title code");
            return false;
        }
        hooks.HookFunction(PhysicsWorld::PrepareJoints, &PrepareJoints);
        hooks.HookFunction(PhysicsWorld::PrepareContacts, &PrepareContacts);
        hooks.HookFunction(PhysicsWorld::SolveContacts, &Solve<true, false>);
        hooks.HookFunction(PhysicsWorld::SolveJoints, &Solve<false, true>);
        hooks.HookFunction(PhysicsWorld::SolveCombined, &Solve<true, true>);
        return true;
    }
}
