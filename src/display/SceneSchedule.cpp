#include <foundry/display/SceneSchedule.hpp>

#include <foundry/graphics/Composition.hpp>

#include <stdexcept>

namespace foundry::display
{
    SceneSchedule::SceneSchedule(graphics::FilterStack& filters) :
        registry(filters)
    {
        using namespace graphics;
        for (bool deferred : { false, true })
        {
            // USA 0x1EE955 and 0x1EEB06 choose one of two places for the same weapon list.
            // Optional operations preserve their incoming colour when there is no work.
            const std::array passes = {
                ScenePass{ FramePass{ Sky, {}, MainCamera }, true },
                ScenePass{ FramePass{ World, { Sky }, MainCamera }, true },
                ScenePass{ FramePass{ Characters, { deferred ? World : Viewmodel }, Geometry }, true },
                ScenePass{ FramePass{ Translucent, { Characters }, Geometry }, true },
                ScenePass{ FramePass{ Viewmodel, { deferred ? MuzzleFlash : World }, deferred ? Foreground : Geometry }, true },
                ScenePass{ FramePass{ ReflectedSky, {}, Reflection } },
                ScenePass{ FramePass{ SecondaryLightVolumes, { ReflectedSky }, Reflection } },
                ScenePass{ FramePass{ SecondaryEmissions, { SecondaryLightVolumes }, Reflection } },
                ScenePass{ FramePass{ SecondaryParticles, { SecondaryEmissions }, Reflection } },
                ScenePass{ FramePass{ ResolveReflection, { SecondaryParticles }, Reflection } },
                ScenePass{ FramePass{ Water, { Translucent, ResolveReflection }, RestoredCamera } },
                ScenePass{ FramePass{ ContactShadows, { Water }, Contacts } },
                ScenePass{ FramePass{ GroundCover, { ContactShadows }, Grass } },
                ScenePass{ FramePass{ Decals, { GroundCover }, Details }, true },
                ScenePass{ FramePass{ Casings, { Decals }, Details }, true },
                ScenePass{ FramePass{ LateWorld, { Casings }, Details }, true },
                ScenePass{ FramePass{ Glass, { LateWorld }, Effects }, true },
                ScenePass{ FramePass{ Sparks, { Glass }, Effects }, true },
                ScenePass{ FramePass{ Tracers, { Sparks }, Effects }, true },
                ScenePass{ FramePass{ LightVolumes, { Tracers }, Effects } },
                ScenePass{ FramePass{ ParticleGlow, { LightVolumes }, Effects } },
                ScenePass{ FramePass{ ParticleHalo, { ParticleGlow }, Effects } },
                ScenePass{ FramePass{ ResolveGlow, { ParticleGlow, ParticleHalo }, Effects } },
                ScenePass{ FramePass{ Particles, { Tracers, ResolveGlow }, Effects }, true },
                ScenePass{ FramePass{ CompositeGlow, { Particles, ResolveGlow }, Effects }, true },
                ScenePass{ FramePass{ CameraBlur, { CompositeGlow }, CameraMotion }, true },
                ScenePass{ FramePass{ MuzzleFlash, { CameraBlur }, CameraMotion }, true },
                ScenePass{ FramePass{ ScreenTint, { deferred ? Viewmodel : MuzzleFlash }, Foreground }, true },
                ScenePass{ FramePass{ Interface, { ScreenTint }, Foreground } }
            };
            if (!registry.AddSchedule(passes))
                throw std::logic_error("Invalid built-in scene dependencies");
        }
    }

    std::span<const Identifier> SceneSchedule::Get(bool deferred, Input input) const noexcept
    {
        return registry.GetStage(deferred, input);
    }
}
