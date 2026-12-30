#include <foundry/fixes/LedgeClimb.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/fixes/UnitResidency.hpp>

#include <algorithm>
#include <cmath>
#include <memory>

namespace foundry::fixes
{
    namespace
    {
        /// One return route tied to a particular unit's geometry.
        struct Route
        {
            std::uint8_t Level;  ///< Mission number on disc.
            int Unit;            ///< One-based unit carrying the lip.
            std::size_t Index;   ///< Independent history within this mission.
            detail::Ledge Ledge; ///< Opening observed in the collision mesh and live walks.
        };

        /// Measured upper edges and landing heights. See docs/backtracking.md for the approaches.
        constexpr std::array Routes = {
            Route{ 1, 4, 0, { { -649.88f, 26.20f, 236.89f }, { .6102f, -.7923f }, 22.02f, 1.9f, 1.55f, { -1.9f, 3.1f } } },
            Route{ 3, 1, 0, { { 59.29f, 3.74f, 80.f }, { 1.f, 0.f }, .54f, 2.5f, .35f, { -6.4f, 10.6f } } },
            Route{ 3, 2, 1, { { -49.78f, -4.55f, 204.25f }, { 1.f, 0.f }, -6.11f, 1.5f, .48f, { -1.8f, 1.8f } } },
            Route{ 4, 1, 0, { { -189.7f, 22.44f, -88.86f }, { 0.f, -1.f }, 20.1f, 1.1f, .35f, { -2.4f, 1.1f } } },
            Route{ 4, 4, 1, { { -311.3f, 22.95f, -8.8f }, { 1.f, 0.f }, 21.05f, .48f, 1.02f, { -.9f, .75f } } },
            Route{ 4, 6, 2, { { -376.9f, 9.15f, -8.8f }, { 1.f, 0.f }, 7.225f, .48f, 1.02f, { -.9f, .75f } } },
            Route{ 5, 2, 0, { { 11.64f, 2.895f, 13.44f }, { 0.f, -1.f }, 2.094f, .55f, .32f, { -1.05f, .95f } } },
            Route{ 5, 3, 1, { { 3.45f, 5.70f, 153.26f }, { 0.f, -1.f }, 3.43f, .85f, .92f, { -1.3f, 1.1f }, true } },
            Route{ 5, 4, 2, { { -16.1f, 1.91f, 173.07f }, { 1.f, 0.f }, 1.24f, .56f, .32f, { -1.05f, 1.05f } } },
            Route{ 6, 2, 0, { { 67.35f, 6.28f, 37.25f }, { 0.f, 1.f }, 4.615f, .85f, 1.92f, { -1.1f, 1.2f } } },
            Route{ 6, 2, 1, { { 79.f, 3.615f, 27.04f }, { 0.f, -1.f }, 3.f, .8f, .32f, { -1.4f, 1.2f } } },
            Route{ 6, 4, 2, { { 71.45f, 3.01f, -117.02f }, { 0.f, 1.f }, 2.f, .85f, .48f, { -3.8f, 3.8f } } },
            Route{ 6, 6, 3, { { 184.54f, 3.f, -26.3f }, { 1.f, 0.f }, 2.f, .55f, .32f, { -.92f, 1.15f } } },
            Route{ 8, 2, 0, { { -57.f, -13.35f, -127.f }, { -.7071f, -.7071f }, -14.06f, .9f, .32f, { -1.5f, 1.4f } } },
            Route{ 8, 3, 1, { { -29.55f, -21.56f, -102.95f }, { -.7071f, -.7071f }, -22.59f, .7f, .63f, { -1.85f, 1.85f } } },
            Route{ 8, 5, 2, { { 113.49f, -28.275f, -97.4f }, { .7071f, -.7071f }, -29.8f, .73f, .33f, { -1.95f, 1.95f } } }
        };

        /// @param view Active and retained terrain for this step.
        /// @param unit Terrain required by a crossing.
        /// @return Generation of this load, or zero if a handover has left that terrain unavailable.
        std::uint64_t Terrain(const UnitView& view, int unit) noexcept
        {
            for (std::size_t i = 0; i < view.GetSize(); ++i)
            {
                const auto& slot = view[i];
                if (slot.Active && slot.Resident == unit && slot.State == black::UnitSlot::Ready)
                    return view.GetGeneration(i);
            }
            return 0;
        }
    }

    void detail::LedgeProgress::Update(const Ledge& ledge, std::uint64_t load, Approach& approach, std::array<float, 4>& move) noexcept
    {
        if (generation != load)
        {
            *this = {};
            generation = load;
        }

        const auto& feet = approach.Feet;
        const auto& last = approach.Previous;
        const auto [nx, nz] = ledge.Toward;
        const float x = feet[0] - ledge.Lip[0];
        const float z = feet[2] - ledge.Lip[2];
        const float depth = x * nx + z * nz;
        const float side = x * nz - z * nx;
        const float dx = feet[0] - last[0];
        const float dz = feet[2] - last[2];
        const float rise = feet[1] - last[1];
        const float dt = approach.Seconds;
        const float travel = .15f + 7.f * dt;
        if (!load || !(dt > 0 && dt <= .2f && dx * dx + dz * dz <= travel * travel && std::abs(rise) <= .25f + 12.f * dt &&
                       depth >= -9.f && depth <= 4.f && side >= ledge.Descent[0] - 1.f && side <= ledge.Descent[1] + 1.f &&
                       feet[1] >= ledge.Floor - 2.f && feet[1] <= ledge.Lip[1] + 1.5f))
        {
            above = false;
            pressure = elapsed = 0;
            return;
        }

        // Require a continuous trip over this edge. A player starting below, even in the
        // correct unit, has no way to climb into a section never visited.
        const float height = ledge.Lip[1] - feet[1];
        if (depth >= 0 && side >= ledge.Descent[0] && side <= ledge.Descent[1] && height > -1.1f && height < .45f)
            above = true;
        if (above && depth < -.2f && height >= .5f && feet[1] <= ledge.Floor + 1.2f && rise < 0)
        {
            descended = true;
            above = false;
        }

        const float radius = .5f * approach.Diameter;
        const float along = move[0] * nx + move[2] * nz;
        if (!descended || !(radius > 0 && radius <= .6f && std::abs(side) <= ledge.HalfWidth && depth >= -ledge.Depth - radius &&
                            depth <= .16f && height >= -.35f && feet[1] >= ledge.Floor - .55f && along > .72f &&
                            approach.Speed >= 1.5f && approach.Speed <= 6.f && std::isfinite(approach.VerticalSpeed) &&
                            (!ledge.Overhead || approach.LookUp > .35f)))
        {
            pressure = elapsed = 0;
            return;
        }

        // Wait for a sustained push against a blocked face. The broken Town floor is open
        // underneath. There, approach while looking up and stay within the hole as we rise.
        if (elapsed == 0)
        {
            const float forward = dx * nx + dz * nz;
            const bool contact = ledge.Overhead ? depth < -.35f && forward > 0 : depth <= radius - ledge.Depth && std::abs(forward) <= .7f * dt;
            if (!contact || height < .5f || feet[1] > ledge.Floor + .8f || std::abs(rise) > dt)
            {
                pressure = 0;
                return;
            }
            pressure += dt;
            if (pressure < .15f)
                return;
        }
        elapsed += dt;
        if (elapsed > 3.f)
            return;

        // USA 0x1DF6CC snaps a grounded body to floors up to 25 cm below unless it is
        // rising at least 0.1 m/s. Ask for that minimum rise. BLACK adds it to the scaled
        // Move at 0x1F0AD4, so subtract it here to keep the climb bounded.
        approach.VerticalSpeed = .1f;
        const float lift = std::clamp((height + .2f) * 8.f, 0.f, 3.f);
        const float approachRate = ledge.Overhead ? 0.f : .8f;
        const float reach = height <= .15f ? 2.5f : approachRate;
        move[0] = nx * reach / approach.Speed;
        move[1] = (lift - approach.VerticalSpeed) / approach.Speed;
        move[2] = nz * reach / approach.Speed;
    }

    void LedgeClimb::Update(black::Character& body, std::array<float, 4>& move, float speed) noexcept
    {
        // Even two drops in the same unit must require independent descents.
        static_assert(std::ranges::all_of(Routes, [](const Route& route)
        {
            return route.Index < std::tuple_size_v<decltype(crossings)> &&
                   std::ranges::count_if(Routes, [&](const Route& other)
            {
                return other.Level == route.Level && other.Index == route.Index;
            }) == 1;
        }));

        const auto* world = black::World::Get();
        if (!world || !UnitResidency::IsEnabled(*world) || body.LifeState != black::Character::Alive || body.Kinematic || !body.Collider)
        {
            Reset();
            return;
        }

        const auto owner = GPointer<const black::Character>::Of(&body);
        if (actor != owner || key != body.Object.ID())
        {
            Reset();
            actor = owner;
            key = body.Object.ID();
            previous = body.Position;
        }

        detail::Approach approach = { body.Position, previous, body.Diameter, body.VerticalSpeed, speed, world->Timer.Delta, body.View.Forward.Direction[1] };
        previous = body.Position;
        const auto view = UnitResidency::Capture(*world);
        for (const auto& route : Routes)
        {
            if (world->Level == route.Level)
                crossings[route.Index].Update(route.Ledge, Terrain(view, route.Unit), approach, move);
        }
        if (approach.VerticalSpeed != body.VerticalSpeed)
            body.VerticalSpeed = approach.VerticalSpeed;
    }

    void LedgeClimb::Reset() noexcept
    {
        *this = {};
    }

    void LedgeClimb::Install(HookGroup& hooks)
    {
        if (!black::World::Current || !black::LookController::ReadInput)
            return;
        hooks.HookFunction(black::LookController::ReadInput, [climb = std::make_shared<LedgeClimb>()](auto& original, GPointer<black::LookController> controller)
        {
            original(controller);
            if (auto* world = black::World::Get(); world && controller.Get() == &world->Local.Controls && controller->Body.Get() == &world->Local)
                climb->Update(world->Local, controller->Move, controller->Speed);
        });
    }
}
