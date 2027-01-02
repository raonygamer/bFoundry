#include <foundry/display/SceneSchedule.hpp>

#include <foundry/graphics/Composition.hpp>

#include <stdexcept>

namespace foundry::display
{
    SceneSchedule::SceneSchedule(graphics::FilterStack& filters) :
        registry(filters)
    {
        using namespace graphics;
        constexpr Identifier ReflectionColor("foundry:reflection_color");
        constexpr Identifier Emission("foundry:emission");
        constexpr Identifier Halo("foundry:halo");
        constexpr Identifier History("foundry:glow_history");
        constexpr Identifier ForegroundColor("foundry:foreground_color");
        for (bool deferred : { false, true })
        {
            std::vector<ScenePass> passes;
            const auto geometry = [&](Identifier name, Input stage)
            {
                passes.push_back({ { name, {}, stage, { SceneColor, SceneDepth, SceneVelocity }, { SceneColor, SceneDepth, SceneVelocity } }, true });
            };
            const auto overlay = [&](Identifier name, Input stage)
            {
                passes.push_back({ { name, {}, stage, { SceneColor, SceneDepth }, { SceneColor } }, true });
            };
            // Attachment clears initialize the first version. Conditional views preserve the
            // incoming version when skipped. Per-unit and secondary targets are not boundaries.
            passes.push_back({ { Sky, {}, MainCamera, {}, { SceneColor, SceneDepth, SceneVelocity } }, true });
            geometry(World, MainCamera);
            // USA 0x1EE955 and 0x1EEB06 choose one of two places for the same weapon list.
            if (!deferred)
                geometry(Viewmodel, Geometry);
            geometry(Characters, Geometry);
            geometry(Translucent, Geometry);
            passes.push_back({ { ReflectedSky, {}, Reflection, {}, { ReflectionColor } } });
            for (auto name : { SecondaryLightVolumes, SecondaryEmissions, SecondaryParticles, ResolveReflection })
                passes.push_back({ { name, {}, Reflection, { ReflectionColor }, { ReflectionColor } } });
            passes.push_back({ { Water, {}, RestoredCamera, { SceneColor, SceneDepth, SceneVelocity, ReflectionColor }, { SceneColor, SceneDepth, SceneVelocity } } });
            passes.push_back({ { ContactShadows, {}, Contacts, { SceneColor, SceneDepth }, { SceneColor } } });
            passes.push_back({ { GroundCover, {}, Grass, { SceneColor, SceneDepth, SceneVelocity }, { SceneColor, SceneDepth, SceneVelocity } } });
            overlay(Decals, Details);
            geometry(Casings, Details);
            geometry(LateWorld, Details);
            geometry(Glass, Effects);
            geometry(Sparks, Effects);
            geometry(Tracers, Effects);
            passes.push_back({ { LightVolumes, { Tracers }, Effects, { SceneDepth }, { Emission } } });
            passes.push_back({ { ParticleGlow, {}, Effects, { Emission }, { Emission } } });
            passes.push_back({ { ParticleHalo, { ParticleGlow }, Effects, { SceneDepth }, { Halo } } });
            passes.push_back({ { ResolveGlow, {}, Effects, { Emission, Halo, History }, { History } } });
            // Resolve restores the main attachments before the full-size particle queue.
            passes.push_back({ { Particles, { ResolveGlow }, Effects, { SceneColor, SceneDepth, SceneVelocity }, { SceneColor, SceneVelocity } }, true });
            passes.push_back({ { CompositeGlow, {}, Effects, { SceneColor, History }, { SceneColor } }, true });
            overlay(CameraBlur, CameraMotion);
            geometry(MuzzleFlash, CameraMotion);
            if (deferred)
                geometry(Viewmodel, Foreground);
            overlay(ScreenTint, Foreground);
            passes.push_back({ { Interface, {}, Foreground, { SceneColor, SceneDepth, SceneVelocity }, { ForegroundColor } } });
            if (!registry.AddSchedule(passes, std::array{ History }, std::array{ ForegroundColor }))
                throw std::logic_error("Invalid built-in scene dependencies");
        }
    }

    std::span<const Identifier> SceneSchedule::Get(bool deferred, Input input) const noexcept
    {
        return registry.GetStage(deferred, input);
    }
}
