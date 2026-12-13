#include <foundry/debug/PhysicsTrace.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>

namespace foundry::debug
{
    namespace
    {
        /// 0x7DAEA builds contacts. The tail call below rewrites them in place as solver constraints.
        constexpr game::CodeSite BeforeSolve = { 0x0007DAEF, "8B 4E 18 5E E9 ? ? ? ? CC CC CC" };
        constexpr std::uint32_t BodyLimit = 256;    ///< Upper bound per update.
        constexpr std::uint32_t JointLimit = 128;   ///< Maximum linked joints retained per update.
        constexpr std::uint32_t ContactLimit = 512; ///< Maximum contact points copied per update.
    }

    PhysicsTrace::PhysicsTrace(bjit::guest::Machine& cpu) :
        machine(cpu)
    {
    }

    bool PhysicsTrace::Start()
    {
        if (observer)
        {
            return true;
        }
        if (!game::Present(game::CodeSearch(machine), "physics inspector", std::array{ BeforeSolve }))
        {
            return false;
        }
        observer.emplace(machine).HookInstruction(BeforeSolve.Address, [this](bjit::hook::InstructionContext& context)
        {
            const GPointer<black::PhysicsSolver> solver(context.GetRegister(bjit::guest::Register::ESI));
            if (solver && solver->World && solver->Pairs)
            {
                Record(*solver);
            }
        });
        return true;
    }

    void PhysicsTrace::Stop()
    {
        observer.reset();
    }

    bool PhysicsTrace::IsRecording() const noexcept
    {
        return observer.has_value();
    }

    std::shared_ptr<const PhysicsStep> PhysicsTrace::GetStep(std::size_t ago) const
    {
        std::lock_guard lock(mutex);
        if (ago >= used)
        {
            return {};
        }
        const auto& step = history[(next + history.size() - 1 - ago) % history.size()];
        if (!published || published->Sequence != step.Sequence)
        {
            published = std::make_shared<PhysicsStep>(step);
        }
        return published;
    }

    std::size_t PhysicsTrace::GetSize() const
    {
        std::lock_guard lock(mutex);
        return used;
    }

    void PhysicsTrace::Record(const black::PhysicsSolver& solver)
    {
        const auto& world = *solver.World;
        if (world.ContactCount > world.ContactCapacity || world.ContactStride != sizeof(black::PhysicsContact) || (world.ContactCount && !world.Contacts))
        {
            return;
        }
        pending.Sequence = ++sequence;
        pending.World = solver.World.GetAddress();
        pending.Fixed = world.Fixed.GetAddress();
        pending.Seconds = world.Step;
        pending.RestLimit = world.RestLimit;
        pending.Gravity = world.Gravity;
        pending.Candidates = solver.Pairs->Count;
        pending.ContactCount = world.ContactCount;
        pending.BodyCount = world.BodyCount;
        pending.JointCount = world.JointCount;
        pending.Bodies.clear();
        pending.Contacts.clear();
        pending.Joints.clear();
        const auto bodies = std::min(BodyLimit, world.BodyCount);
        const auto joints = std::min(JointLimit, world.JointCount);
        const auto contacts = std::min(ContactLimit, world.ContactCount);
        pending.Bodies.reserve(bodies);
        pending.Joints.reserve(joints);
        pending.Contacts.reserve(contacts);
        const auto bodyEnd = bjit::guest::ToAddress(world.BodyListEnd.data());
        auto body = world.FirstBody;
        for (std::uint32_t i = 0; i < bodies && body && body.GetAddress() != bodyEnd; i++, body = body->Next)
        {
            pending.Bodies.push_back({ body.GetAddress(), body->ID, body->Flags, body->Position, body->Linear, body->Angular, body->Impulse });
        }
        const auto jointEnd = bjit::guest::ToAddress(&world.Joints);
        auto joint = world.Joints.Next;
        for (std::uint32_t i = 0; i < joints && joint && joint.GetAddress() != jointEnd; i++, joint = joint->Next)
        {
            if (joint->A && joint->B)
            {
                pending.Joints.push_back({ joint->A.GetAddress(), joint->B.GetAddress(), joint->A->Position, joint->B->Position });
            }
        }
        for (std::uint32_t i = 0; i < contacts; i++)
        {
            const auto& point = world.Contacts[i];
            pending.Contacts.push_back({ point.A.GetAddress(), point.B.GetAddress(), point.PointA, point.PointB, point.Normal, point.Relative });
        }

        std::lock_guard lock(mutex);
        std::swap(history[next], pending);
        used = std::min(used + 1, history.size());
        next = (next + 1) % history.size();
    }
}
