#include <foundry/fixes/ConstraintSolver.hpp>

#include <cstdio>
#include <cstdlib>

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
            std::exit(EXIT_FAILURE);
        }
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
int main()
{
    CheckFriction();
    CheckPair();
    CheckJoint();
    CheckOrder();
}
