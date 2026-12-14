#include <foundry/debug/SolverCapture.hpp>
#include <foundry/fixes/BodyIntegrator.hpp>

#include <algorithm>
#include <array>

namespace foundry::debug
{
    namespace
    {
        /// @param live Body in the current world.
        /// @return The numerical state without the world, property table or linked list.
        black::PhysicsBody Detach(black::PhysicsBody live)
        {
            live.World = nullptr;
            live.Next = nullptr;
            live.Properties = nullptr;
            return live;
        }
    }

    bool SolverCapture::Begin(const black::PhysicsWorld& world)
    {
        if (!world.Responses || world.ContactStride != sizeof(black::PhysicsContact) || world.JointStride != sizeof(black::JointConstraint) ||
            world.ContactCount > world.ContactCapacity || world.ContactCount > RowLimit || world.JointCount > RowLimit || (world.ContactCount && !world.Contacts))
            return false;

        const auto timing = fixes::BodyIntegrator::Current(world);
        Seconds = world.Step;
        Share = timing.Share;
        CountRest = timing.CountRest;
        SampleRest = timing.SampleRest;
        FrameTime = fixes::BodyIntegrator::HasFrameTime(world);
        Split = FrameTime;
        FiniteRotation = Split;
        Gravity = world.Gravity;
        GravityStep = world.GravityStep;
        RestLimit = world.RestLimit;
        RestSteps = world.RestSteps;
        Iterations = world.Iterations;
        Bodies.clear();
        Joints.clear();
        Contacts.clear();
        Bodies.reserve(std::min(BodyLimit, world.BodyCount));
        Joints.reserve(world.JointCount);
        Contacts.reserve(world.ContactCount);

        std::array<GPointer<black::PhysicsBody>, BodyLimit> slots = {};
        const auto add = [&](GPointer<black::PhysicsBody> body, bool active)
        {
            if (!body || body->ID >= slots.size() || (active && !body->Properties))
                return false;
            auto& slot = slots[body->ID];
            if (slot)
                return !active && slot == body;
            slot = body;
            auto& sample = Bodies.emplace_back();
            sample.State = Detach(*body);
            sample.Active = active;
            if (active)
            {
                sample.Properties = *body->Properties;
                sample.Initial = world.Responses[body->ID];
            }
            return true;
        };

        const auto end = bjit::guest::ToAddress(world.BodyListEnd.data());
        for (auto body = world.FirstBody; body.GetAddress() != end; body = body->Next)
        {
            if (!add(body, true))
                return false;
        }
        for (std::uint32_t i = 0; i < world.ContactCount; ++i)
        {
            const auto& point = world.Contacts[i];
            if (!add(point.A, false) || !add(point.B, false))
                return false;
            auto& copy = Contacts.emplace_back(point.A->ID, point.B->ID, point);
            copy.Point.A = nullptr;
            copy.Point.B = nullptr;
        }
        auto link = world.Joints.Next;
        for (std::uint32_t i = 0; i < world.JointCount; ++i)
        {
            if (!link || link.Get() == &world.Joints || !link->Frames || !link->Limits || !add(link->A, false) || !add(link->B, false))
                return false;
            Joints.emplace_back(link->A->ID, link->B->ID, link->Flags, *link->Frames, *link->Limits);
            link = link->Next;
        }
        return !Bodies.empty() && (!world.JointCount || link.Get() == &world.Joints);
    }

    void SolverCapture::RecordResponses(const black::PhysicsWorld& world)
    {
        for (auto& body : Bodies)
        {
            if (body.Active)
                body.Solved = world.Responses[body.State.ID];
        }
    }

    bool SolverCapture::Finish(const black::PhysicsWorld& world)
    {
        const auto end = bjit::guest::ToAddress(world.BodyListEnd.data());
        auto body = world.FirstBody;
        for (auto& sample : Bodies)
        {
            if (!sample.Active)
                break;
            if (!body || body.GetAddress() == end || body->ID != sample.State.ID)
                return false;
            sample.Integrated = Detach(*body);
            body = body->Next;
        }
        return body.GetAddress() == end;
    }
}
