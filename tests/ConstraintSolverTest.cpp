#include <foundry/black/Physics.hpp>
#include <foundry/debug/SolverCapture.hpp>
#include <foundry/debug/SolverReplay.hpp>
#include <foundry/fixes/BodyIntegrator.hpp>
#include <foundry/fixes/ConstraintSolver.hpp>
#include <foundry/fixes/ContactPreparation.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/fixes/JointPreparation.hpp>
#include <runner/tests/Suite.hpp>

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

/// Exact binary fractions keep these tests independent of the title and its assets.
namespace
{
    /// Stops at the first violated constraint.
    ///
    /// @param condition Expected relationship.
    /// @param message Constraint under test.
    void Check(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "constraints: %s\n", message);
            throw runner::tests::Failure{};
        }
    }

    /// Match the title's symmetric layer indexing without changing neighbouring pairs.
    void CheckLayers()
    {
        black::CollisionLayers layers = { 14, 14, 7, {} };
        layers.Excluded[1] = 0x80000000;
        const auto original = layers.Excluded;
        Check(layers.SetExcluded(3, 3, true) == false && layers.Excluded[1] == 0x80002000, "select the player pair");
        Check(layers.SetExcluded(3, 3, true) == true, "retain an existing exclusion");
        Check(layers.SetExcluded(3, 3, false) == true && layers.Excluded == original, "release only this pair");
        Check(layers.SetExcluded(13, 2, true) == false && layers.SetExcluded(2, 13, false) == true, "both orders share a bit");
        Check(!layers.SetExcluded(14, 1, true) && !layers.SetExcluded(1, 14, true), "reject unknown layers");
        layers.Words = 6;
        Check(!layers.SetExcluded(13, 13, true) && layers.Excluded == original, "reject a short mask");
    }

    /// @return A fixed plane with three orthogonal response columns and unit inverse mass.
    black::ContactConstraint Plane()
    {
        black::ContactConstraint row = {};
        row.B.BodyID = UINT32_MAX;
        row.Axes[0][0] = row.Axes[1][1] = row.Axes[2][2] = 1.f;
        row.First.Normal[3] = 1.f;
        row.Projection.Y[3] = 0.5f;
        row.Projection.Z[3] = 0.25f;
        return row;
    }

    /// Checks both body orders, including the unused response of a stationary body.
    void CheckContactOrder()
    {
        black::PhysicsContact contact = {};
        contact.Normal[0] = contact.Tangent[1] = contact.Bitangent[2] = 1.f;
        contact.StaticFriction = 0.75f;
        contact.SlidingFriction = 0.5f;
        contact.PointA[1] = 1.f;
        contact.PointB[1] = 2.f;
        black::PhysicsBody a = {};
        black::PhysicsBody b = {};
        a.ID = 2;
        b.ID = 7;
        a.Flags = 8;
        b.Flags = 4;
        a.InverseMass = b.InverseMass = 1.f;
        b.InverseInertiaTail[0] = 0.5f;

        const auto reversed = foundry::fixes::PrepareContact(contact, a, b);
        Check(reversed.A.BodyID == 7 && reversed.B.BodyID == 2 && reversed.A.Offset[1] == 2.f, "dynamic body first");
        Check(reversed.Axes[0][0] == -1.f && reversed.Axes[1][1] == -1.f && reversed.Axes[2][2] == 1.f, "preserve basis handedness");
        Check(reversed.Projection.X.Flags == 8 && reversed.Second.Normal == black::Vector4{}, "inactive body excluded");
        Check(reversed.First.Normal[2] == 1.f && reversed.First.Normal[3] == 1.f, "normal torque and inverse mass");

        a.Flags |= 4;
        const auto pair = foundry::fixes::PrepareContact(contact, a, b);
        Check(pair.A.BodyID == 2 && pair.B.BodyID == 7 && pair.Projection.X.Flags == 9, "participation and material flags");
        Check(pair.Projection.Y[3] == 0.75f && pair.Projection.Z[3] == 0.5f, "friction coefficients");
        Check(pair.Second.Normal[2] == -1.f && pair.Second.Normal[3] == 1.f, "second angular response");
        Check(pair.Projection.X.XYZ[0] > 0.249f && pair.Projection.X.XYZ[0] < 0.251f, "both masses and rotated inertia");
    }

    /// Verifies the title's separate direct impulse and its vertical restitution term.
    void CheckContactTargets()
    {
        black::PhysicsContact contact = {};
        contact.Normal[1] = contact.Tangent[0] = contact.Bitangent[2] = 1.f;
        contact.Restitution = 0.5f;
        contact.PointB[1] = 1.f;
        contact.Relative[1] = 2.f;
        black::PhysicsBody a = {};
        black::PhysicsBody b = {};
        a.Flags = 4;
        a.InverseMass = 1.f;
        const auto vertical = foundry::fixes::PrepareContact(contact, a, b);
        const float mass = vertical.Projection.Y[0];
        Check(vertical.Target[3] == mass && vertical.Target[0] == 4.f * mass, "vertical rebound and direct correction");
        Check(vertical.Impulse == black::Vector4{}, "reset contact impulses");
        contact.Normal = { 1.f, 0.f, 0.f };
        contact.Tangent = { 0.f, 1.f, 0.f };
        contact.PointB = { 1.f, 0.f, 0.f };
        contact.Relative = { 2.f, 0.f, 0.f };
        const auto horizontal = foundry::fixes::PrepareContact(contact, a, b);
        Check(horizontal.Target[0] == 3.f * mass && horizontal.Target[3] == mass, "horizontal restitution omitted");
    }

    /// Checks the transition at both static friction thresholds and persistence of direct correction.
    void CheckFriction()
    {
        for (float sign : { -1.f, 1.f })
        {
            auto row = Plane();
            row.Impulse[0] = 1.f;
            row.Target = { 0.f, sign * 0.5f, sign * 0.375f, 2.f };
            black::BodyResponse body = {};
            foundry::fixes::SolveConstraints(&body, { &row, 1 }, {}, 1);
            Check(body.Linear[0] == 0.f && body.Position[0] == 2.f, "separate direct and accumulated motion");
            Check(body.Linear[1] == (sign < 0.f ? -0.25f : 0.5f) && body.Linear[2] == sign * 0.375f, "sliding and sticking");
        }
    }

    /// Checks unequal inverse masses and the sign of each body's rotation.
    void CheckPair()
    {
        auto row = Plane();
        row.Projection.X.Flags = 1;
        row.B.BodyID = 1;
        row.First.Normal[1] = 2.f;
        row.Second.Normal = { 0.f, 3.f, 0.f, 0.5f };
        row.Target = { 2.f, 0.f, 0.f, 1.f };
        black::BodyResponse bodies[2] = {};
        foundry::fixes::SolveConstraints(bodies, { &row, 1 }, {}, 1);
        Check(bodies[0].Linear[0] == 2.f && bodies[1].Linear[0] == -1.f, "mass-weighted pair");
        Check(bodies[0].Angular[1] == 4.f && bodies[1].Angular[1] == -6.f, "angular pair");
        Check(bodies[0].Rotation[1] == 2.f && bodies[1].Rotation[1] == -3.f, "direct rotation");
    }

    /// Checks that the final angular axis is unpacked from the correct three columns.
    void CheckJoint()
    {
        black::JointConstraint row = {};
        row.B.BodyID = UINT32_MAX;
        row.First.Linear[1][3] = 1.f;
        row.First.Linear[2][3] = 2.f;
        row.First.Angular[0][3] = 3.f;
        row.AngularBounds = { 0.f, 0.f, 2.f, 1.f };
        row.LinearImpulse[3] = 4.f;
        row.AngularImpulse[3] = 5.f;
        black::BodyResponse body = {};
        foundry::fixes::SolveConstraints(&body, {}, { &row, 1 }, 1);
        Check(body.Angular[0] == 2.f && body.Angular[1] == 4.f && body.Angular[2] == 6.f, "packed angular response");
        Check(row.LinearImpulse[3] == 4.f && row.AngularImpulse[3] == 5.f, "bounds survive impulse writes");
    }

    /// Verifies that pose corrections affect the basis and tensor without carrying to the next step.
    void CheckRotation()
    {
        black::PhysicsWorld world = {};
        black::PhysicsBody body = {};
        black::BodyProperties properties = {};
        black::BodyResponse response = {};
        body.Orientation[3] = 1.f;
        response.Rotation[2] = 2.f;
        properties.InverseInertia = { 2.f, 4.f, 8.f };
        properties.InverseMass = 0.25f;
        foundry::fixes::BodyIntegrator{ world, 1.f, true }.Integrate(body, response, properties);
        Check(body.AxisX == black::Vector3{ 0.f, 1.f, 0.f } && body.AxisY == black::Vector3{ -1.f, 0.f, 0.f }, "quarter turn");
        Check(body.Orientation[2] == body.Orientation[3] && body.Orientation[2] == 0.70710677f, "normalized orientation");
        Check(body.InverseInertiaX == black::Vector3{ 4.f, 0.f, 0.f } && body.InverseInertiaTail == black::Vector3{ 8.f, 2.f, 0.f }, "world tensor");
        Check(body.InverseMass == 0.25f && body.Angular == black::Vector3{} && response.Rotation == black::Vector4{}, "direct turn consumed");
    }

    /// Distinguishes pose motion from retained motion over a fractional step.
    void CheckIntegration()
    {
        black::PhysicsWorld world = {};
        black::PhysicsBody body = {};
        black::BodyProperties properties = {};
        black::BodyResponse response = {};
        world.GravityStep[1] = -0.25f;
        body.Orientation[3] = 1.f;
        body.Impulse[0] = body.Linear[0] = response.Linear[0] = 1.f;
        response.Position[0] = 0.5f;
        body.Motion[1] = response.Angular[1] = 1.f;
        properties.LinearDamping = properties.AngularDamping = 0.75f;
        properties.LinearLimit = 2.f;
        properties.AngularLimit = 3.f;
        properties.AngularWeight = 4.f;
        properties.InverseMass = 0.5f;
        foundry::fixes::BodyIntegrator{ world, 0.5f, false }.Integrate(body, response, properties);
        Check(body.Position[0] == 3.5f && body.Linear[0] == 1.f && body.Angular[1] == 1.f, "pose before damping and speed limit");
        Check(body.ImpulseSquared == 3.f, "weighted motion after limits");
        Check(body.Impulse == black::Vector3{ 0.f, -0.25f, 0.f } && body.Motion == black::Vector3{}, "next step gravity");
        Check(response.Linear == black::Vector4{} && response.Position == black::Vector4{} && response.Angular == black::Vector4{}, "responses consumed");
    }

    /// Long updates consume every console tick and leave no backlog when the rate recovers.
    void CheckFrameClock()
    {
        using namespace foundry::fixes;
        constexpr float Retail = 1.f / 30.f;
        FrameCounter counter;
        Check(counter.Advance(0.5f) == 0 && counter.Advance(2.75f) == 3, "fractional carry into a long frame");
        Check(counter.Advance(0.75f) == 1 && counter.Advance(0.25f) == 0, "no backlog at high frame rate");
        Check(FrameCounter::Remaining(1, 3) == 0 && FrameCounter::Remaining(5, 3) == 2, "saturate countdowns");
        Check(FrameClock::LimitSeconds(0.f, Retail) == 0.f, "frozen clock");
        Check(FrameClock::LimitSeconds(10.f, Retail) == FrameClock::MaximumSteps * Retail, "bound a stalled frame");
        for (const unsigned rate : { 5u, 6u, 8u, 10u, 12u, 15u, 20u, 24u, 30u, 60u, 120u })
        {
            const float duration = 1.f / static_cast<float>(rate);
            Check(FrameClock::LimitSeconds(duration, Retail) == duration, "preserve elapsed frame duration");
            black::PhysicsWorld world = {};
            world.RestLimit = 1.f;
            world.RestSteps = 30;
            black::PhysicsBody body = {};
            body.Orientation[3] = 1.f;
            black::BodyResponse response = {};
            FrameCounter rest;
            const float share = duration / Retail;
            for (unsigned i = 0; i < rate; ++i)
                BodyIntegrator{ world, share, rest.Advance(share) }.Integrate(body, response, {});
            Check(body.RestCount == 30, "one second of rest independent of update rate");
        }
    }

    /// The sleep count advances on console boundaries only and resets at the exact threshold.
    void CheckSleep()
    {
        black::PhysicsWorld world = {};
        black::PhysicsBody body = {};
        black::BodyProperties properties = {};
        black::BodyResponse response = {};
        world.RestSteps = 2;
        world.RestLimit = 1.f;
        properties.LinearLimit = 4.f;
        body.Orientation[3] = 1.f;
        body.RestCount = 1;
        const foundry::fixes::BodyIntegrator step = { world, 0.5f, true };
        foundry::fixes::BodyIntegrator{ world, 0.5f, false }.Integrate(body, response, properties);
        Check(body.RestCount == 1, "hold fractional rest");
        body.Linear[0] = 0.5f;
        step.Integrate(body, response, properties);
        Check(body.RestCount == 1, "increasing motion below threshold");
        step.Integrate(body, response, properties);
        step.Integrate(body, response, properties);
        Check(body.RestCount == 2, "advance and saturate rest");
        body.Linear[0] = 1.f;
        step.Integrate(body, response, properties);
        Check(body.RestCount == 0, "reset at threshold");
    }

    /// A two-update oscillation must be able to sleep at every phase of a four-update interval.
    void CheckRestSampling()
    {
        black::PhysicsWorld world = {};
        world.RestSteps = 20;
        world.RestLimit = 1.f;
        black::BodyProperties properties = {};
        properties.LinearLimit = 4.f;
        for (unsigned phase = 0; phase < 4; ++phase)
        {
            black::PhysicsBody body = {};
            black::BodyResponse response = {};
            body.Orientation[3] = 1.f;
            for (unsigned i = 0; i < 84; ++i)
            {
                body.Linear[0] = i % 2 ? 0.25f : 0.125f;
                const foundry::fixes::BodyIntegrator step = { world, 0.25f, i % 4 == phase };
                step.Integrate(body, response, properties);
            }
            Check(body.RestCount == 20, "sleep independent of contact phase");
            body.Linear[0] = 1.f;
            foundry::fixes::BodyIntegrator{ world, 0.25f, false }.Integrate(body, response, properties);
            Check(body.RestCount == 0 && body.ImpulseSquared == 1.f, "immediate wake between samples");
        }
    }

    /// @param id Index of a unit body with no initial motion.
    /// @return An active body with identity orientation and unit inertia.
    black::PhysicsBody JointBody(std::uint32_t id)
    {
        black::PhysicsBody body = {};
        body.ID = id;
        body.Flags = 4;
        body.Orientation[3] = 1.f;
        body.AxisX[0] = body.AxisY[1] = body.AxisZ[2] = 1.f;
        body.InverseMass = body.InverseInertiaX[0] = body.InverseInertiaTail[0] = body.InverseInertiaTail[1] = 1.f;
        return body;
    }

    /// @param input Intentionally inconsistent capture.
    /// @return Whether input validation rejected the record.
    bool RejectCapture(const nlohmann::json& input)
    {
        try
        {
            foundry::debug::SolverCapture::Decode(input);
        }
        catch (const std::invalid_argument&)
        {
            return true;
        }
        return false;
    }

    /// Checks sparse slots, fixed partners, repeated contacts and signed-zero round trips.
    void CheckCapture()
    {
        using foundry::debug::SolverCapture;
        SolverCapture sample = {};
        sample.Seconds = 1.f / 120.f;
        sample.FrameTime = true;
        sample.Share = 0.25f;
        sample.Iterations = 10;
        auto& first = sample.Bodies.emplace_back();
        first.State = JointBody(39);
        first.Active = true;
        first.Integrated = first.State;
        first.Solved.Rotation[1] = -0.f;
        first.Properties.LinearDamping = 0.0000001234567f;
        sample.Bodies.emplace_back().State.ID = 11;
        auto& link = sample.Joints.emplace_back();
        link.A = 39;
        link.B = 11;
        link.Limits.Twist = 2;
        black::PhysicsContact point = {};
        point.Normal[1] = 1.f;
        sample.Contacts.emplace_back(39, 11, point);
        sample.Contacts.emplace_back(39, 11, point);
        sample.Split = true;
        sample.FiniteRotation = true;
        sample.SampleRest = true;
        auto input = nlohmann::json::parse(sample.Encode().dump());
        const auto copy = SolverCapture::Decode(input);
        Check(input == copy.Encode() && copy.Contacts.size() == 2 && copy.Bodies.size() == 2, "lossless capture");
        Check(std::signbit(copy.Bodies.front().Solved.Rotation[1]), "signed response");
        Check(copy.Bodies.front().Properties.LinearDamping == sample.Bodies.front().Properties.LinearDamping, "damping precision");
        Check(copy.Split && copy.FiniteRotation && copy.SampleRest, "split solver captured");
        input["rest_ticks"] = 4u;
        Check(SolverCapture::Decode(input).RestTicks == 4, "preserve multiple rest ticks");
        input["rest_ticks"] = 7u;
        Check(RejectCapture(input), "reject excess rest ticks");
        input.erase("rest_ticks");
        input["count_rest"] = true;
        Check(SolverCapture::Decode(input).RestTicks == 1, "legacy rest decision");
        input.erase("sample_rest");
        Check(!SolverCapture::Decode(input).SampleRest, "legacy per-update rest history");
        input["version"] = 2u;
        input.erase("finite_rotation");
        const auto prior = SolverCapture::Decode(input);
        Check(prior.Split && !prior.FiniteRotation, "initial split bounds preserved");
        input["version"] = 1u;
        input.erase("split_impulses");
        Check(!SolverCapture::Decode(input).Split, "legacy frame timing keeps coupled constraints");
        input["version"] = 4u;
        Check(RejectCapture(input), "unknown solver version");
        input = sample.Encode();
        input["joints"][0]["a"] = 1u;
        Check(RejectCapture(input), "unknown joint body");
        input["joints"][0]["a"] = 39u;
        input["bodies"][1]["id"] = 39u;
        Check(RejectCapture(input), "duplicate body id");
        input["bodies"][1]["id"] = 11u;
        input["contacts"][1]["normal"].push_back(0.f);
        Check(RejectCapture(input), "extra vector lane");
        input = sample.Encode();
        input["contacts"][1]["a"] = -1;
        Check(RejectCapture(input), "negative response slot");
        input = sample.Encode();
        input["seconds"] = 0.f;
        Check(RejectCapture(input), "zero timestep");
    }

    /// @return An isolated unit body falling from rest in a field of 16 m/s squared.
    foundry::debug::SolverCapture FallingBody()
    {
        foundry::debug::SolverCapture sample = {};
        sample.Seconds = 1.f / 32.f;
        sample.Share = 1.f;
        sample.Iterations = 2;
        sample.RestSteps = 30;
        sample.RestTicks = 1;
        sample.Gravity[1] = -16.f;
        sample.GravityStep[1] = -1.f / 64.f;
        auto& body = sample.Bodies.emplace_back();
        body.Active = true;
        body.State = JointBody(39);
        body.State.Impulse[1] = sample.GravityStep[1];
        body.Properties.InverseMass = 1.f;
        body.Properties.InverseInertia.fill(1.f);
        body.Properties.LinearLimit = body.Properties.AngularLimit = 8.f;
        body.Integrated = body.State;
        body.Integrated.Linear[1] = body.Integrated.Position[1] = sample.GravityStep[1];
        body.Integrated.ImpulseSquared = 1.f / 4096.f;
        return sample;
    }

    /// Verifies reference checks, per-step rescaling and repeated runs without a mapped title.
    void CheckReplay()
    {
        using foundry::debug::SolverReplay;
        auto sample = FallingBody();
        for (unsigned steps = 2; steps <= foundry::fixes::FrameClock::MaximumSteps; ++steps)
        {
            SolverReplay retail(sample);
            SolverReplay slow(sample);
            for (unsigned i = 0; i < steps; ++i)
                retail.Step();
            slow.Step(static_cast<float>(steps) * sample.Seconds);
            const auto& reference = retail.GetBody(39);
            const auto& body = slow.GetBody(39);
            Check(std::abs(reference.Position[1] - body.Position[1]) < 0.000001f, "free fall follows consecutive retail steps");
            Check(body.Linear[1] == reference.Linear[1] * static_cast<float>(steps), "gravity consumed exactly once");
        }
        auto predicted = sample;
        predicted.FrameTime = true;
        predicted.Share = 4.f;
        predicted.Seconds *= predicted.Share;
        predicted.GravityStep[1] *= predicted.Share * predicted.Share;
        auto& falling = predicted.Bodies.front().State;
        falling.Impulse[1] = predicted.GravityStep[1];
        falling.PredictMotion();
        Check(falling.Linear[1] == predicted.GravityStep[1] && falling.Impulse[1] == 0.f, "bounds include pending gravity");
        Check(SolverReplay(predicted).Step().VerticalSpeed == -2., "captured prediction is not repeated");
        Check(SolverReplay(predicted).Step(sample.Seconds * 0.5f).VerticalSpeed == -0.25, "rescale gravity from a predicted capture");
        SolverReplay changing(sample);
        for (const float share : { 0.5f, 2.f, 2.5f, 3.f, 3.75f, 5.f, 6.f, 0.25f, 1.f })
        {
            const auto result = changing.Step(share * sample.Seconds);
            Check(std::abs(result.VerticalSpeed + 16. * result.Time) < 0.00001, "gravity through long frames and recovery");
        }
        const auto control = SolverReplay(sample).Step();
        Check(!control.ResponseDifferences && !control.IntegrationDifferences, "free motion control");
        Check(control.VerticalSpeed == -0.5 && control.LinearEnergy == 0.125, "kinetic energy and motion");
        sample.Bodies.front().Solved.Linear[0] = 1.f;
        sample.Bodies.front().Integrated.Position[0] = 1.f;
        const auto changed = SolverReplay(sample).Step();
        Check(changed.ResponseDifferences == 1 && changed.IntegrationDifferences == 1, "detect divergent references");
        SolverReplay first(sample);
        SolverReplay second(sample);
        const auto half = first.Step(1.f / 64.f);
        Check(half.VerticalSpeed == -0.25 && half.Height == -1. / 256., "gravity rescaled by squared duration");
        second.Step(1.f / 64.f);
        for (std::uint32_t i = 0; i < 2048; ++i)
        {
            const float duration = i % 2 ? 1.f / 64.f : 1.f / 128.f;
            const auto a = first.Step(duration);
            const auto b = second.Step(duration);
            Check(a.Height == b.Height && a.LinearEnergy == b.LinearEnergy && a.Time == b.Time, "repeatable rate changes");
        }
    }

    /// Checks that sharing a fixed surface does not merge independent moving bodies.
    void CheckIsolation()
    {
        using namespace foundry::debug;
        auto sample = FallingBody();
        auto other = sample.Bodies.front();
        other.State.ID = 4;
        sample.Bodies.push_back(other);
        auto& floor = sample.Bodies.emplace_back();
        floor.State.ID = 12;
        floor.State.Flags = 1;
        black::PhysicsContact point = {};
        point.PointA[1] = -0.125f;
        point.Normal[1] = point.Tangent[0] = point.Bitangent[2] = 1.f;
        point.StaticFriction = 0.5f;
        point.SlidingFriction = 0.25f;
        sample.Contacts.emplace_back(4, 12, point);
        sample.Contacts.emplace_back(39, 12, point);
        sample.Contacts.emplace_back(39, 12, point);
        ReplayOptions options = {};
        options.Island = 39;
        options.UniqueContacts = true;
        options.Penetration = 0.f;
        options.Friction = 0.f;
        SolverReplay one(sample, options);
        const auto result = one.Step();
        Check(result.Contacts == 1 && result.Penetration == 0.125, "independent island with exact duplicate");
        const auto& row = one.GetContacts().front();
        Check(row.A.BodyID == 39 && row.Target[3] == 0.f && row.Projection.Y[3] == 0.f, "material and overlap controls");
        options.Contacts = { { 0 } };
        Check(!SolverReplay(sample, options).Step().Contacts, "selection uses source indices");
        options.Contacts.reset();
        options.UniqueContacts = false;
        Check(SolverReplay(sample, options).Step().Contacts == 2, "preserve duplicate rows by default");
    }

    /// An off-centre overlap may move and rotate a body but must not accelerate it.
    void CheckSplitContact()
    {
        using namespace foundry::fixes;
        auto a = JointBody(0);
        auto b = JointBody(1);
        b.Flags = 0;
        black::PhysicsContact contact = {};
        contact.Normal[1] = contact.Tangent[0] = contact.Bitangent[2] = 1.f;
        contact.PointA[0] = contact.PointB[0] = 0.5f;
        contact.PointB[1] = 0.25f;
        contact.StaticFriction = 0.75f;
        contact.SlidingFriction = 0.5f;
        contact.Restitution = 0.5f;
        for (const float share : { 1.f, 0.25f, 1.5f, 2.f, 2.5f, 3.f, 5.f, 6.f })
        {
            black::BodyResponse result = {};
            auto row = PrepareContact(contact, a, b, share);
            SolveSplitConstraints(&result, { &row, 1 }, {}, {}, 10);
            Check(result.Linear == black::Vector4{} && result.Angular == black::Vector4{}, "overlap cannot launch or spin");
            Check(result.Rotation[2] > 0.f && std::abs(result.Position[1] + 0.5f * result.Rotation[2] - std::min(0.125f * share, 0.25f)) < 0.000001f, "normal recovery at the contact");
            Check(row.Impulse[0] == 0.f && row.Impulse[1] == 0.f && row.Impulse[2] == 0.f, "pose correction cannot drive friction");
        }
        contact.Relative[1] = 0.125f;
        auto row = PrepareContact(contact, a, b, 1.f);
        Check(row.Target[0] == row.Projection.Y[0] * 0.1875f, "retain physical rebound");
        contact.PointB[1] = -0.25f;
        row = PrepareContact(contact, a, b, 1.f);
        black::BodyResponse result = {};
        SolveSplitConstraints(&result, { &row, 1 }, {}, {}, 10);
        Check(result.Position == black::Vector4{} && result.Linear == black::Vector4{}, "no impulse while closing free space");
        contact.PointB[1] = 0.f;
        contact.Relative[1] = 0.25f;
        row = PrepareContact(contact, a, b, 3.f, -0.25f);
        Check(row.Target[0] == row.Projection.Y[0] * 0.25f, "gravity alone cannot launch a body");
        contact.Relative[1] = 0.625f;
        row = PrepareContact(contact, a, b, 3.f, -0.25f);
        Check(row.Target[0] == row.Projection.Y[0] * 0.625f, "settle when the rebound cannot survive the next gravity increment");
        contact.Relative[1] = 1.f;
        row = PrepareContact(contact, a, b, 3.f, -0.25f);
        Check(row.Target[0] == row.Projection.Y[0] * 1.375f, "bounce uses the incident speed before gravity");
        contact.Relative[1] = 0.5f;
        for (const float share : { 1.5f, 3.f, 6.f })
        {
            contact.PointB[1] = -0.25f;
            row = PrepareContact(contact, a, b, share);
            Check(row.Target[0] == row.Projection.Y[0] * 0.25f, "stop at the surface without an early bounce");
            contact.PointB[1] = 0.f;
            row = PrepareContact(contact, a, b, share);
            Check(row.Target[0] == row.Projection.Y[0] * 0.75f, "keep restitution at the surface");
        }
    }

    /// Tangential response depends on physical slip and loading, independent of the existing overlap.
    void CheckSplitFriction()
    {
        using namespace foundry::fixes;
        auto a = JointBody(0);
        auto b = JointBody(1);
        b.Flags = 0;
        black::PhysicsContact contact = {};
        contact.Normal[1] = contact.Tangent[0] = contact.Bitangent[2] = 1.f;
        contact.StaticFriction = 0.5f;
        contact.SlidingFriction = 0.25f;
        contact.Relative = { 1.f, 0.25f, 0.f };
        const auto solve = [&](float overlap)
        {
            contact.PointB[1] = overlap;
            auto row = PrepareContact(contact, a, b, 1.f);
            black::BodyResponse result = {};
            SolveSplitConstraints(&result, { &row, 1 }, {}, {}, 10);
            return result;
        };
        const auto touching = solve(0.f);
        const auto overlapping = solve(0.125f);
        Check(touching.Linear[0] > 0.f && touching.Linear[0] == touching.Linear[1] * contact.SlidingFriction, "sliding response to physical motion");
        Check(touching.Linear == overlapping.Linear && touching.Position[1] < overlapping.Position[1], "overlap does not increase friction");
        contact.StaticFriction = contact.SlidingFriction = 0.f;
        Check(solve(0.125f).Linear[0] == 0.f, "no tangential response without friction");
    }

    /// Existing anchor and twist errors must use the pose accumulators in either body order.
    void CheckSplitJoint()
    {
        using namespace foundry::fixes;
        auto a = JointBody(0);
        auto b = JointBody(1);
        b.Position[0] = 0.25f;
        black::JointFrames frames = {};
        frames.OrientationA[3] = frames.Linear[3] = 1.f;
        frames.OrientationB.fill(0.5f);
        black::JointLimits limits = {};
        limits.SwingStep = limits.TwistStep = 0.125f;
        for (const float share : { 1.5f, 2.f, 2.5f, 3.f, 3.75f, 5.f, 6.f })
        {
            black::JointConstraint row = {};
            JointCorrection correction;
            const auto coordinates = JointCoordinates::Compute(a, b, frames, limits, share, &correction);
            coordinates.Write(row, a, b, nullptr, 0, &correction);
            black::BodyResponse result[2] = {};
            SolveSplitConstraints(result, {}, { &row, 1 }, { &correction, 1 }, 10);
            const float closed = result[0].Position[0] - result[1].Position[0];
            Check(closed == std::min(0.125f * share, 0.25f), "long frame cannot overcorrect the anchor gap");
        }
        for (const bool pair : { true, false })
        {
            a.Flags = pair ? 4u : 0u;
            black::JointConstraint row = {};
            JointCorrection correction;
            const auto coordinates = JointCoordinates::Compute(a, b, frames, limits, 1.f, &correction);
            coordinates.Write(row, a, b, nullptr, 0, &correction);
            black::BodyResponse result[2] = {};
            SolveSplitConstraints(result, {}, { &row, 1 }, { &correction, 1 }, 10);
            Check(result[0].Position[0] - result[1].Position[0] == 0.125f, "anchor gap closes directly");
            Check(pair ? result[0].Position[0] == -result[1].Position[0] : result[0].Position[0] == 0.f, "respect mass and fixed endpoint");
            for (const auto& axis : coordinates.Angular)
            {
                float recovered = 0.f;
                for (std::size_t i = 0; i < 3; ++i)
                    recovered += axis[i] * (result[0].Rotation[i] - result[1].Rotation[i]);
                Check(recovered > 0.f && recovered <= 0.0625f, "bounded orientation recovery");
            }
            for (const auto& body : result)
                Check(body.Linear == black::Vector4{} && body.Angular == black::Vector4{}, "joint gap cannot add momentum");
        }
    }

    /// Exercises singular and nearly singular rotations through preparation and the actual iteration loop.
    void CheckFoldedJoints()
    {
        using namespace foundry::fixes;
        const auto a = JointBody(0);
        const auto b = JointBody(1);
        black::JointFrames frames = {};
        frames.OrientationA[3] = frames.Linear[3] = 1.f;
        black::JointLimits limits = {};
        limits.TwistCosine = limits.SwingCosine = 0.8f;
        limits.TwistStep = limits.SwingStep = 0.1f;
        const auto solve = [&](const black::Vector4& orientation)
        {
            frames.OrientationB = orientation;
            black::JointConstraint row = {};
            JointCorrection correction;
            const auto coordinates = JointCoordinates::Compute(a, b, frames, limits, 1.f, &correction);
            coordinates.Write(row, a, b, nullptr, 0, &correction);
            black::BodyResponse result[2] = {};
            SolveSplitConstraints(result, {}, { &row, 1 }, { &correction, 1 }, 10);
            const auto& change = result[0].Rotation;
            const float angle = 2.f * std::hypot(change[0], change[1], change[2]);
            Check(angle > 0.f && angle < 0.1f, "finite angular recovery near a singularity");
            Check(result[0].Angular == black::Vector4{} && result[1].Angular == black::Vector4{}, "angular correction cannot add spin");
            return change;
        };
        constexpr float Diagonal = 0.70710678f;
        const auto locked = solve({ Diagonal, Diagonal, 0.f, 0.f });
        Check(locked[0] > 0.f && locked[0] == locked[1], "recover the locked half-turn about its axis");
        Check(locked == solve({ -Diagonal, -Diagonal, 0.f, 0.f }), "equivalent quaternion sign");
        solve({ 0.9999995f, 0.f, 0.f, 0.001f });
        limits.Swing = limits.Twist = 1;
        solve({ 0.f, 1.f, 0.f, 0.f });
        solve({ 1.f, 0.f, 0.f, 0.f });
        limits.Swing = 2;
        solve({ 0.f, 0.f, Diagonal, Diagonal });
        solve({ 0.f, 0.f, 0.7063993f, 0.70781356f });
        limits.Twist = 0;
        solve({ 0.f, 0.f, 1.f, 0.f });
    }

    /// Checks that opening a joint removes its response to spin introduced by another constraint.
    void CheckFreeRotation()
    {
        using namespace foundry::debug;
        auto sample = FallingBody();
        auto other = sample.Bodies.front();
        other.State.ID = 4;
        other.State.Position[0] = 0.25f;
        other.Initial.Angular[0] = 0.125f;
        sample.Bodies.push_back(other);
        auto& link = sample.Joints.emplace_back();
        link.A = 39;
        link.B = 4;
        link.Frames.OrientationA[3] = link.Frames.OrientationB[3] = link.Frames.Linear[3] = 1.f;
        SolverReplay locked(sample);
        locked.Step();
        Check(locked.GetJoints().front().AngularImpulse[0] != 0.f, "locked joint resists relative spin");
        ReplayOptions options = {};
        options.AngularLimits = false;
        SolverReplay free(sample, options);
        free.Step();
        const auto& row = free.GetJoints().front();
        Check(row.AngularImpulse == black::Vector4{} && free.GetBody(4).Angular[0] == 0.125f, "free joint leaves spin unchanged");
        Check(row.LinearImpulse[0] != 0.f && row.LinearImpulse[0] == locked.GetJoints().front().LinearImpulse[0], "linear constraint preserved");
    }

    /// Verifies link order, scaled separation, mass contributions and fixed-body scratch lanes.
    void CheckJointPreparation()
    {
        using foundry::fixes::JointCoordinates;
        auto a = JointBody(1);
        auto b = JointBody(2);
        black::JointFrames frames = {};
        frames.OrientationA[3] = frames.OrientationB[3] = frames.Linear[3] = 1.f;
        black::JointLimits limits = {};
        b.Position[0] = 2.f;
        b.Linear[0] = 0.25f;
        const auto full = JointCoordinates::Compute(a, b, frames, limits, std::nullopt);
        Check(full.LinearLow[0] == 2.25f && full.LinearHigh[0] == 2.25f, "predicted separation");
        const auto scaled = JointCoordinates::Compute(a, b, frames, limits, 0.25f);
        Check(scaled.LinearLow[0] == 0.75f && scaled.LinearHigh[0] == 0.75f, "scale gap independently of motion");
        black::JointConstraint row = {};
        scaled.Write(row, a, b, nullptr, 2);
        Check(row.A.BodyID == 1 && row.B.BodyID == 2 && row.Axes.X.Flags == 5, "participating pair");
        Check(row.Projection[0].Linear[3] == 0.375f && row.Projection[0].Angular[0] == 0.5f, "joint effective mass");
        Check(row.First.Angular[0][3] == 0.5f && row.Second.Angular[0][3] == 0.5f, "packed third angular column");
        a.Flags = 0;
        row.Second.Angular[0][3] = 9.f;
        scaled.Write(row, a, b, nullptr, 2);
        Check(row.A.BodyID == 2 && row.B.BodyID == 1 && row.Axes.X.Flags == 4, "active body first");
        Check(row.Projection[0].Linear[3] == -0.75f && row.Second.Angular[0][3] == 9.f, "reversed correction and unused lanes");
        a.Flags = 4;
        b.Flags = 0;
        frames.OffsetA[1] = 1.f;
        const auto offset = JointCoordinates::Compute(a, b, frames, limits, std::nullopt);
        offset.Write(row, a, b, nullptr, 0);
        Check(row.First.Linear[0][2] == -1.f && row.Projection[0].Linear[0] == 0.5f, "lever contribution to joint response");
    }

    /// Checks that the frame clock at one retail step keeps the title's original rounded separation.
    void CheckRetailGap()
    {
        using foundry::fixes::JointCoordinates;
        auto a = JointBody(1);
        auto b = JointBody(2);
        a.Position[0] = -0.2f;
        b.Position[0] = -0.16f;
        b.Linear[0] = -0.03f;
        black::JointFrames frames = {};
        frames.OrientationA[3] = frames.OrientationB[3] = frames.Linear[3] = 1.f;
        const auto retail = JointCoordinates::Compute(a, b, frames, {}, std::nullopt);
        const auto full = JointCoordinates::Compute(a, b, frames, {}, 1.f);
        Check(full.LinearLow == retail.LinearLow && full.LinearHigh == retail.LinearHigh, "retail gap must not be rounded again");
    }

    /// Verifies the fourth column at 0x78848 and the independent swing and twist dispatches.
    void CheckJointLimits()
    {
        using foundry::fixes::JointCoordinates;
        const auto a = JointBody(1);
        const auto b = JointBody(2);
        black::JointFrames frames = {};
        frames.OrientationA[3] = frames.Linear[3] = 1.f;
        frames.OrientationB.fill(0.5f);
        black::JointLimits limits = {};
        limits.SwingCosine = limits.TwistCosine = 0.5f;
        limits.SwingStep = limits.TwistStep = 0.25f;
        const auto locked = JointCoordinates::Compute(a, b, frames, limits, std::nullopt);
        Check(locked.AngularLow == black::Vector3{ 0.5f, 0.5f, 0.5f } && locked.AngularHigh == locked.AngularLow, "locked frame error");
        limits.Swing = limits.Twist = 1;
        const auto cone = JointCoordinates::Compute(a, b, frames, limits, 0.25f);
        Check(cone.Angular[1][2] == 1.f && cone.Angular[2][1] == 1.f, "cone basis");
        Check(cone.AngularLow == black::Vector3{ 0.125f, 0.125f, 0.f } && cone.AngularHigh == cone.AngularLow, "cone and twist return");
        limits.Swing = 2;
        const auto hinge = JointCoordinates::Compute(a, b, frames, limits, std::nullopt);
        Check(hinge.Angular[1][2] == 1.f && hinge.Angular[2][1] == -1.f && hinge.AngularLow[1] == 0.5f, "hinge limit");
        limits.Swing = 3;
        limits.Twist = 2;
        const auto free = JointCoordinates::Compute(a, b, frames, limits, std::nullopt);
        Check(free.Angular[0][1] == 1.f && free.AngularLow[1] == -0.25f && free.AngularHigh[1] == 0.25f, "unrestricted twist and swing");
    }

    /// Exercises contact feedback and joint cancellation on each of two consecutive passes.
    void CheckOrder()
    {
        auto contact = Plane();
        contact.Target[0] = 1.f;
        contact.Projection.X.XYZ[0] = 1.f;
        black::JointConstraint joint = {};
        joint.B.BodyID = UINT32_MAX;
        joint.Projection[0].Linear[0] = 1.f;
        joint.Axes.X.XYZ[0] = 1.f;
        joint.First.Linear[0][3] = 1.f;
        black::BodyResponse body = {};
        foundry::fixes::SolveConstraints(&body, { &contact, 1 }, { &joint, 1 }, 2);
        Check(contact.Impulse[0] == 2.f && joint.LinearImpulse[0] == -2.f && body.Linear[0] == 0.f, "interleaved passes");
    }
}

/// Runs the solver regression cases.
/// @return Success if every check passed.
static int Run()
{
    CheckContactOrder();
    CheckContactTargets();
    CheckFriction();
    CheckPair();
    CheckCapture();
    CheckReplay();
    CheckSplitContact();
    CheckSplitFriction();
    CheckSplitJoint();
    CheckFoldedJoints();
    CheckLayers();
    CheckFreeRotation();
    CheckIsolation();
    CheckJointPreparation();
    CheckRetailGap();
    CheckJointLimits();
    CheckJoint();
    CheckOrder();
    CheckRotation();
    CheckIntegration();
    CheckFrameClock();
    CheckSleep();
    CheckRestSampling();
    return 0;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
