#include <foundry/game/Posture.hpp>

#include <runner/tests/Suite.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

/// Checks the model-space result seen by the renderer, including inherited animation and a non-identity skin map.
namespace
{
    using black::MuzzleTransform;
    using black::Vector4;
    using foundry::game::Posture;
    using runner::tests::Suite;

    constexpr unsigned Count = black::WeaponBones::SoldierJoints; ///< Number of joints on the native soldier.

    /// @param a First position.
    /// @param b Second position.
    /// @return Distance excluding the payload in the fourth lane.
    float Distance(const Vector4& a, const Vector4& b)
    {
        return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
    }

    /// A bent leg on each side and a spine with an existing forward pitch.
    struct Model
    {
        std::array<MuzzleTransform, Count> Frames{}; ///< Skin in physical palette order.
        std::array<std::int32_t, Count> Map{};       ///< Logical joint to skin lookup.

        /// @param joint Logical joint number.
        /// @return Frame at the corresponding entry.
        MuzzleTransform& operator[](unsigned joint)
        {
            return Frames[Map[joint]];
        }

        /// @param low Whether the legs are already in a crouch.
        explicit Model(bool low = false)
        {
            const float y = low ? .64f : .94f;
            for (unsigned i = 0; i < Count; ++i)
            {
                Map[i] = static_cast<std::int32_t>(Count - 1 - i);
                (*this)[i] = { { 1, 0, 0, 8 }, { 0, 1, 0, 9 }, { 0, 0, 1, 10 }, { 0, y, 0, 11 } };
            }
            for (unsigned i = 3; i <= 6; ++i)
                (*this)[i].Position = { .003f * i, y + .12f * (i - 2), .01f * i, 11.f };
            (*this)[15].Position = { .018f, y + .52f, .08f, 11.f };
            (*this)[16].Position = { .018f, y + .59f, .12f, 11.f };
            for (float side : { -1.f, 1.f })
            {
                const unsigned arm = side > 0.f ? 7 : 11;
                (*this)[arm].Position = { side * .06f, y + .42f, .02f, 11.f };
                (*this)[arm + 1].Position = { side * .16f, y + .47f, .05f, 11.f };
                (*this)[arm + 2].Position = { side * .18f, y + .27f, .2f, 11.f };
                (*this)[arm + 3].Position = { side * .07f, y + .42f, .45f, 11.f };
                const unsigned leg = side > 0.f ? 17 : 21;
                (*this)[leg].Position = { side * .10f, y - .06f, 0.f, 11.f };
                (*this)[leg + 1].Position = { side * .14f, y * .52f, low ? .32f : .11f, 11.f };
                (*this)[leg + 2].Position = { side * .17f, .11f, side * .06f, 11.f };
                (*this)[leg + 3].Position = { side * .17f, .06f, .2f, 11.f };
            }
        }
    };

    /// Check every link and the sight line on both sides and throughout the transition.
    void Sweep()
    {
        for (const bool low : { false, true })
        {
            Model original(low);
            for (unsigned angle = 0; angle < 16; ++angle)
            {
                const float radians = float(angle) * std::numbers::pi_v<float> / 8.f;
                for (unsigned step = 1; step <= 42; ++step)
                {
                    const float x = .01f * float(step) * std::cos(radians);
                    const float z = .01f * float(step) * std::sin(radians);
                    auto adjusted = original;
                    const auto motion = Posture::Follow(adjusted.Frames, adjusted.Map, { x, 0.f, z });
                    RUNNER_CHECK(motion.has_value());
                    RUNNER_CHECK(std::abs(adjusted[16].Position[0] - original[16].Position[0] - x) < .00001f);
                    RUNNER_CHECK(std::abs(adjusted[16].Position[2] - original[16].Position[2] - z) < .00001f);
                    RUNNER_CHECK(adjusted[16].Up[1] > adjusted[6].Up[1] && adjusted[6].Up[1] > adjusted[5].Up[1]);
                    // Keep the sight near level (under nine degrees) and flex the knees.
                    RUNNER_CHECK(adjusted[6].Up[1] > .987f);
                    RUNNER_CHECK(adjusted[2].Position[1] < original[2].Position[1] - .001f * float(step));
                    for (unsigned i : { 19u, 20u, 23u, 24u })
                        RUNNER_CHECK(adjusted[i].Position == original[i].Position);
                    constexpr std::array<unsigned, Count> Parent = { 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 6, 11, 12, 13, 6, 15, 2, 17, 18, 19, 2, 21, 22, 23 };
                    for (unsigned i = 3; i < Count; ++i)
                    {
                        const auto parent = Parent[i];
                        const auto before = Distance(original[i].Position, original[parent].Position);
                        const auto after = Distance(adjusted[i].Position, adjusted[parent].Position);
                        RUNNER_CHECK(std::abs(before - after) < .00001f);
                        const auto& frame = adjusted[i];
                        RUNNER_CHECK(frame.Position[3] == 11 && frame.Up[3] == 9 && frame.Right[3] == 8 && frame.Forward[3] == 10);
                    }
                    auto wrist = original[14];
                    motion->Chest.Apply(wrist);
                    RUNNER_CHECK(Distance(wrist.Position, adjusted[14].Position) < .00001f);
                }
            }
        }
    }

    /// Invalid partial-detail rigs must remain byte-for-byte usable by the title.
    void Incomplete()
    {
        Model original;
        for (unsigned mode = 0; mode < 5; ++mode)
        {
            Model adjusted = original;
            if (mode == 0)
                adjusted.Map[11] = adjusted.Map[10];
            if (mode == 1)
                adjusted.Map[4] = -1;
            if (mode == 2)
                adjusted[18].Position = adjusted[17].Position;
            if (mode == 3)
                adjusted[16].Position = adjusted[2].Position;
            if (mode == 4)
                adjusted[23].Position[0] = 2.f;
            const auto before = adjusted.Frames;
            RUNNER_CHECK(!Posture::Follow(adjusted.Frames, adjusted.Map, { .42f, 0.f, 0.f }));
            for (unsigned i = 0; i < before.size(); ++i)
            {
                const auto& a = before[i];
                const auto& b = adjusted.Frames[i];
                RUNNER_CHECK(a.Position == b.Position && a.Up == b.Up && a.Right == b.Right && a.Forward == b.Forward);
            }
        }
        RUNNER_CHECK(!Posture::Follow(original.Frames, original.Map, {}));
        RUNNER_CHECK(!Posture::Follow(original.Frames, original.Map, { 0.f, 0.f, std::numeric_limits<float>::quiet_NaN() }));
        RUNNER_CHECK(!Posture::Follow(original.Frames, original.Map, { 5.f, 0.f, 0.f }));
    }

    const Suite Movement(BRUNNER_TEST_NAME, "spine-and-feet", Sweep);   ///< Both stances with planted ankles.
    const Suite Detail(BRUNNER_TEST_NAME, "missing-bones", Incomplete); ///< No partial application.
}
