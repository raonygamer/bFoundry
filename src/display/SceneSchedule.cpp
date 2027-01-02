#include <foundry/display/SceneSchedule.hpp>

#include <foundry/graphics/Composition.hpp>

#include <stdexcept>

namespace foundry::display
{
    SceneSchedule::SceneSchedule()
    {
        using namespace graphics;
        for (bool deferred : { false, true })
        {
            // USA 0x1EE955 and 0x1EEB06 choose one of two places for the same weapon list.
            // Optional operations preserve their incoming colour when there is no work.
            const std::array passes = {
                FramePass{ Sky, {}, MainCamera },
                FramePass{ World, { Sky }, MainCamera },
                FramePass{ Characters, { deferred ? World : Viewmodel }, Geometry },
                FramePass{ Translucent, { Characters }, Geometry },
                FramePass{ Viewmodel, { deferred ? MuzzleFlash : World }, deferred ? Foreground : Geometry },
                FramePass{ ReflectedSky, {}, Reflection },
                FramePass{ SecondaryLightVolumes, { ReflectedSky }, Reflection },
                FramePass{ SecondaryEmissions, { SecondaryLightVolumes }, Reflection },
                FramePass{ SecondaryParticles, { SecondaryEmissions }, Reflection },
                FramePass{ ResolveReflection, { SecondaryParticles }, Reflection },
                FramePass{ Water, { Translucent, ResolveReflection }, RestoredCamera },
                FramePass{ ContactShadows, { Water }, Contacts },
                FramePass{ GroundCover, { ContactShadows }, Grass },
                FramePass{ Decals, { GroundCover }, Details },
                FramePass{ Casings, { Decals }, Details },
                FramePass{ LateWorld, { Casings }, Details },
                FramePass{ Glass, { LateWorld }, Effects },
                FramePass{ Sparks, { Glass }, Effects },
                FramePass{ Tracers, { Sparks }, Effects },
                FramePass{ LightVolumes, { Tracers }, Effects },
                FramePass{ ParticleGlow, { LightVolumes }, Effects },
                FramePass{ ParticleHalo, { ParticleGlow }, Effects },
                FramePass{ ResolveGlow, { ParticleGlow, ParticleHalo }, Effects },
                FramePass{ Particles, { Tracers, ResolveGlow }, Effects },
                FramePass{ CompositeGlow, { Particles, ResolveGlow }, Effects },
                FramePass{ CameraBlur, { CompositeGlow }, CameraMotion },
                FramePass{ MuzzleFlash, { CameraBlur }, CameraMotion },
                FramePass{ ScreenTint, { deferred ? Viewmodel : MuzzleFlash }, Foreground },
                FramePass{ Interface, { ScreenTint }, Foreground }
            };
            if (!plans[deferred].Compile(passes))
                throw std::logic_error("Invalid built-in scene dependencies");
        }
    }

    std::span<const Identifier> SceneSchedule::Get(bool deferred, Input input) const noexcept
    {
        return plans[deferred].GetStage(input);
    }
}
