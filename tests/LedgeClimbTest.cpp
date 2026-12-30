#include <foundry/fixes/detail/LedgeProgress.hpp>

#include <runner/tests/Suite.hpp>

#include <cmath>

/// Tests of the movement offered to the solver, independent of a particular mission.
namespace
{
    using namespace foundry::fixes::detail;
    using runner::tests::Suite;

    /// A three-metre drop with the top at the origin. Return toward positive X.
    constexpr Ledge Edge = { { 0, 0, 0 }, { 1, 0 }, -3.f, 1.5f, .35f, { -1.5f, 1.5f } };

    /// Movement history for one simulated player.
    struct Player
    {
        Ledge Opening = Edge;                                                                            ///< Measured face or overhead opening.
        LedgeProgress Progress;                                                                          ///< History of the surveyed descent.
        std::uint64_t Load = 1;                                                                          ///< One load of the supporting geometry.
        Approach State = { .Diameter = 1.f, .VerticalSpeed = -1.f, .Speed = 4.5f, .Seconds = 1.f / 30 }; ///< Capsule and controller.

        /// @param x Distance along the return direction.
        /// @param y Height relative to the lip.
        /// @param z Offset across the opening.
        /// @param input Direction toward or away from the ledge.
        /// @return The command sent to the physics controller.
        std::array<float, 4> Step(float x, float y, float z = 0, float input = 1)
        {
            State.Previous = State.Feet;
            State.Feet = { x, y, z, 0 };
            std::array<float, 4> move = { input, 0, 0, 0 };
            Progress.Update(Opening, Load, State, move);
            return move;
        }

        /// @param z Path across the opening.
        void Descend(float z = 0)
        {
            State.Feet = { .5f, 0, z, 0 };
            for (int i = 0; i <= 30; ++i)
                Step(.5f - .05f * i, -.1f * i, z, -1);
            for (int i = 0; i < 5; ++i)
                Step(-1.f + .1f * i, -3, z);
        }

        /// @param x Location of a wall.
        /// @param z Lateral position of the player.
        /// @param input Requested horizontal direction.
        /// @return Whether the controller requested any lift during the attempt.
        bool Push(float x = -.5f, float z = 0, float input = 1)
        {
            for (int i = 0; i < 60; ++i)
            {
                if (Step(x, Opening.Floor, z, input)[1] != 0)
                    return true;
            }
            return false;
        }
    };

    /// Landing under a ledge or changing the terrain must never unlock a new route.
    void RequireDescent()
    {
        Player player;
        RUNNER_CHECK(!player.Push());
        player.Step(.2f, 0);
        player.Step(.1f, 0);
        RUNNER_CHECK(!player.Push());
        player.Descend(3);
        RUNNER_CHECK(!player.Push());
        player.Descend();
        ++player.Load;
        RUNNER_CHECK(!player.Push());
        player.Descend();
        player.Load = 0;
        RUNNER_CHECK(!player.Push());
    }

    /// A real descent grants a return only at that face and only under sustained pressure.
    void RequireContact()
    {
        Player player;
        player.Descend();
        RUNNER_CHECK(!player.Push(-2));
        RUNNER_CHECK(!player.Push(-.5f, 2));
        RUNNER_CHECK(!player.Push(-.5f, 0, -1));
        RUNNER_CHECK(!player.Push(-.5f, 0, 0));
        RUNNER_CHECK(player.Step(-.5f, -3)[1] == 0);
        RUNNER_CHECK(player.Push());
        RUNNER_CHECK(player.Step(-.5f, -3, 0, -1)[1] == 0);
        RUNNER_CHECK(player.Push());
        for (int i = 0; i < 100; ++i)
            player.Step(-.5f, -3);
        RUNNER_CHECK(!player.Push());
    }

    /// The wide Foundry bank funnels returns to one narrow section of the face.
    void RequireOpening()
    {
        Player player;
        player.Opening.Descent = { -1.5f, 5.f };
        player.Descend(-3);
        RUNNER_CHECK(!player.Push(-.5f, -3));
        RUNNER_CHECK(player.Push());
        Player opposite;
        opposite.Opening = player.Opening;
        opposite.Descend(3);
        RUNNER_CHECK(!opposite.Push());
    }

    /// Walking against the low sill behind the Dockyard railing requires a real step down.
    void RequireSill()
    {
        Player player;
        player.Opening.Floor = -.615f;
        RUNNER_CHECK(!player.Push());
        player.Step(.3f, 0);
        player.Step(.15f, 0);
        player.Step(0, 0);
        for (int i = 1; i <= 8; ++i)
            player.Step(-.1f * i, -.075f * i, 0, -1);
        RUNNER_CHECK(player.Push());

        // A second opening in this same unit has the same generation, but its own history.
        Player other;
        other.Opening = player.Opening;
        RUNNER_CHECK(!other.Push());
    }

    /// A player should keep full control of ordinary walking and falling near the wall.
    void PreserveMovement()
    {
        Player player;
        player.Descend();
        player.State.VerticalSpeed = -2.f;
        for (int i = 0; i < 15; ++i)
        {
            const auto move = player.Step(-.5f + .04f * i, -3);
            RUNNER_CHECK(move[0] == 1 && move[1] == 0 && player.State.VerticalSpeed == -2.f);
        }
        player.State.Speed = 0;
        RUNNER_CHECK(!player.Push());
        player.State.Speed = 4.5f;
        RUNNER_CHECK(!player.Push(-.5f, 0, 0));
        RUNNER_CHECK(player.State.VerticalSpeed == -2.f);
        RUNNER_CHECK(player.Push());
        player.State.VerticalSpeed = -.3f;
        const auto stop = player.Step(-.5f, -2.9f, 0, 0);
        RUNNER_CHECK(stop[0] == 0 && stop[1] == 0 && player.State.VerticalSpeed == -.3f);
    }

    /// The walkable room below the broken floor must stay accessible without a climb.
    void RequireGaze()
    {
        Player player;
        player.Opening.Overhead = true;
        player.Descend();
        RUNNER_CHECK(!player.Push());
        player.State.LookUp = .5f;
        RUNNER_CHECK(!player.Push());
        player.Step(-.85f, -3);
        for (int i = 1; i <= 4; ++i)
            RUNNER_CHECK(player.Step(-.85f + .05f * i, -3)[1] == 0);
        const auto rise = player.Step(-.6f, -3);
        RUNNER_CHECK(rise[0] == 0 && rise[1] > 0);
        player.State.LookUp = 0;
        RUNNER_CHECK(player.Step(-.6f, -2.9f)[1] == 0);
    }

    /// The ordinary movement integration should produce a bounded speed at any tested step.
    void CheckRate()
    {
        for (float rate : { 30.f, 60.f, 120.f })
        {
            Player player;
            player.State.Seconds = 1.f / rate;
            player.Descend();
            RUNNER_CHECK(player.Push());
            player.State.VerticalSpeed = -9.f;
            const auto move = player.Step(-.5f, -3);
            const float speed = move[1] * player.State.Speed + player.State.VerticalSpeed;
            RUNNER_CHECK(std::abs(speed - 3.f) < .001f);
            RUNNER_CHECK(move[0] > 0 && move[0] <= 1 && move[2] == 0 && move[3] == 0);
        }
    }

    const Suite History(BRUNNER_TEST_NAME, "descent", RequireDescent);     ///< Physical trip and terrain identity.
    const Suite Contact(BRUNNER_TEST_NAME, "contact", RequireContact);     ///< Direction, location and timeout.
    const Suite Opening(BRUNNER_TEST_NAME, "opening", RequireOpening);     ///< Asymmetric bank and narrow return.
    const Suite Sill(BRUNNER_TEST_NAME, "sill", RequireSill);              ///< Short descents and independent openings.
    const Suite Movement(BRUNNER_TEST_NAME, "movement", PreserveMovement); ///< Ordinary walking, falling and stopping.
    const Suite Gaze(BRUNNER_TEST_NAME, "gaze", RequireGaze);              ///< Voluntary ascent through the broken floor.
    const Suite Rate(BRUNNER_TEST_NAME, "rate", CheckRate);                ///< Solver integration at different frame rates.
}
