#include <foundry/display/FieldOfView.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Camera.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>

namespace foundry::display
{
    namespace
    {
        using black::Camera;
        using black::ParticleView;

        /// Field of view store during zoom.
        ///
        /// @note At 0x001BB2D6 BLACK stores 70 degrees divided by magnification. EAX holds the camera, ECX the
        ///       weapon and XMM0 the magnification at `movss [eax+0x750], xmm1` followed by `mov ecx,
        ///       [ecx+0xF0]`.
        constexpr game::CodeSite StoreView = { 0x001BB2D6, "F3 0F 11 88 50 07 00 00 8B 89 F0 00" };
        /// Frustum construction from the updated tangent.
        ///
        /// @note At 0x002034D6 EBX holds the camera. A call precedes `movaps xmm0, [eax]` and `movaps [esp+0x20],
        ///       xmm0`.
        constexpr game::CodeSite CullingPlanes = { 0x002034D6, "E8 ? ? ? ? 0F 28 00 0F 29 44 24 20" };
        /// Screen projection of a particle.
        ///
        /// @note At 0x0016DF4D EAX holds the view and XMM1 the projection factor for `mulss xmm0, xmm1` followed
        ///       by `movss [esp+0xC], xmm0`.
        constexpr game::CodeSite ParticleSize = { 0x0016DF4D, "F3 0F 59 C1 F3 0F 11 44 24 0C F3 0F" };

        /// Converts a full angle in degrees to its half-angle in radians.
        constexpr float HalfRadians = std::numbers::pi_v<float> / 360.f;

        /// The tangent's scale from the console's view to the setting's, which the options menu changes while the
        /// game runs.
        std::atomic<float> Widening = 1.f;
        std::atomic<int> Degrees = ConsoleFieldOfView; ///< Requested unzoomed angle shared with the menu.
        /// Indexed by WeaponInstance::ID. Publish the target and its travel together.
        std::array<std::atomic<AimZoom>, std::numeric_limits<std::uint8_t>::max() + 1> Sights = {};

        /// The view the zoom's update last stored, on the thread that updates the camera, and how much wider than
        /// the game's it is.
        struct View
        {
            float FieldOfView = 0.f; ///< Angle stored after blending with zoom.
            float Widening = 1.f;    ///< Tangent ratio applied to this camera update.
        };

        thread_local View CurrentView; ///< Most recent zoom adjustment on this camera thread.

        /// Blends the chosen tangent ratio back to unity as the sight reaches full zoom.
        ///
        /// @param context Live registers at StoreView, with the outgoing angle in XMM1.
        void OnStoreView(bjit::hook::InstructionContext& context)
        {
            float& degrees = context.GetXMM(1).F32[0];
            const float zoom = context.GetXMM(0).F32[0];
            const auto* weapon = bjit::guest::ToPointer<const black::WeaponInstance>(context.GetRegister(bjit::guest::Register::ECX));
            const auto* optics = weapon ? weapon->Optics.Get() : nullptr;
            const float sight = optics ? optics->Zoom : 1.f;
            const float wide = Widening.load(std::memory_order_relaxed);
            if (optics && zoom > 1.f)
            {
                const auto requested = Sights[weapon->ID].load(std::memory_order_relaxed);
                const float full = optics->Scoped ? std::max(sight, optics->HighZoom) : sight;
                const float scale = requested.Magnification(zoom, full);
                if (scale > 0.f)
                {
                    // XMM0 goes on to drive the pose, trigger and scope stages. Only
                    // change the projection, using the hip tangent for a true 1x.
                    constexpr float Hip = static_cast<float>(ConsoleFieldOfView) * HalfRadians;
                    degrees = std::atan(std::tan(Hip) * wide / scale) / HalfRadians;
                    CurrentView = { degrees, wide };
                    return;
                }
            }
            // Wide at the hip, the sight's own view once aimed down.
            const float hip = sight > 1.f ? std::clamp((sight - zoom) / (sight - 1.f), 0.f, 1.f) : 1.f;
            const float widening = std::lerp(1.f, wide, hip);
            if (widening != 1.f)
            {
                degrees = std::atan(std::tan(degrees * HalfRadians) * widening) / HalfRadians;
            }
            CurrentView = { degrees, widening };
        }

        /// Applies the same tangent ratio when the camera matches the adjusted field of view.
        ///
        /// @param context Live registers at CullingPlanes.
        void WidenCulling(bjit::hook::InstructionContext& context)
        {
            auto* camera = bjit::guest::ToPointer<Camera>(context.GetRegister(bjit::guest::Register::EBX));
            if (camera->FieldOfView == CurrentView.FieldOfView)
            {
                camera->CullingTangent *= CurrentView.Widening;
            }
        }

        /// Compensates for the widened projection only for a matching view.
        ///
        /// @param context Live registers at ParticleSize.
        void SizeParticles(bjit::hook::InstructionContext& context)
        {
            const auto* view = bjit::guest::ToPointer<const ParticleView>(context.GetRegister(bjit::guest::Register::EAX));
            auto& scale = context.GetXMM(1).F32[0];
            scale = ParticleDistanceScale(view->FieldOfView, scale);
        }
    }

    float ParticleDistanceScale(float angle, float scale) noexcept
    {
        return angle == CurrentView.FieldOfView ? scale / CurrentView.Widening : scale;
    }

    bool WidenView(HookGroup& hooks)
    {
        constexpr std::array Sites = { StoreView, CullingPlanes, ParticleSize };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "the field of view", Sites))
        {
            return false;
        }
        hooks.HookInstruction(StoreView.Address, &OnStoreView);
        hooks.HookInstruction(CullingPlanes.Address, &WidenCulling);
        hooks.HookInstruction(ParticleSize.Address, &SizeParticles);
        return true;
    }

    void SetAimZoom(std::uint8_t weapon, AimZoom zoom) noexcept
    {
        Sights[weapon].store(zoom, std::memory_order_relaxed);
    }

    void SetFieldOfView(int degrees)
    {
        degrees = std::clamp(degrees, LeastFieldOfView, MostFieldOfView);
        if (Degrees.exchange(degrees) == degrees)
        {
            return;
        }
        Widening = std::tan(static_cast<float>(degrees) * HalfRadians) / std::tan(static_cast<float>(ConsoleFieldOfView) * HalfRadians);
        Logger::Debug("display: field of view {} degrees", degrees);
    }

    int GetFieldOfView() noexcept
    {
        return Degrees.load(std::memory_order_relaxed);
    }
}
