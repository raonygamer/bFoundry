#include "Check.hpp"

#include <foundry/display/SceneSchedule.hpp>
#include <foundry/graphics/Composition.hpp>

#include <foundry/host/render/null/NullRenderer.hpp>

#include <algorithm>

namespace foundry::host::tests
{
    namespace
    {
        const TestCase SceneOrder("The first-person pass moves across effects without duplicating the view", []
        {
            using namespace graphics;
            using Schedule = display::SceneSchedule;
            render::Renderer renderer(std::make_unique<render::NullRenderer>(), false);
            FilterStack filters(renderer);
            const Schedule schedule(filters);
            for (bool deferred : { false, true })
            {
                std::vector<Identifier> order;
                for (unsigned i = 0; i < Schedule::Count; ++i)
                {
                    const auto stage = schedule.Get(deferred, static_cast<Schedule::Input>(i));
                    order.insert(order.end(), stage.begin(), stage.end());
                }
                const auto at = [&](Identifier name)
                {
                    return std::ranges::find(order, name);
                };
                RUNNER_CHECK(order.size() == 29);
                for (auto name : order)
                    RUNNER_CHECK(std::ranges::count(order, name) == 1);
                RUNNER_CHECK(order.front() == Sky && order.back() == Schedule::Interface && at(ScreenTint) < at(Schedule::Interface));
                RUNNER_CHECK(at(World) < at(Viewmodel) && at(Viewmodel) < at(ScreenTint));
                RUNNER_CHECK(deferred ? at(MuzzleFlash) < at(Viewmodel) : at(Viewmodel) < at(Characters));
                RUNNER_CHECK(at(Translucent) < at(ReflectedSky) && at(Schedule::ResolveReflection) < at(Water));
                RUNNER_CHECK(at(Decals) < at(Casings) && at(Casings) < at(LateWorld));
                RUNNER_CHECK(at(ParticleHalo) < at(Schedule::ResolveGlow) && at(Schedule::ResolveGlow) < at(Particles));
                RUNNER_CHECK(at(Particles) < at(Schedule::CompositeGlow) && at(Schedule::CompositeGlow) < at(Schedule::CameraBlur));
            }
        });
    }
}
