#include <blackout/display/FieldOfView.hpp>

#include <blackout/Runner.hpp>
#include <blackout/fixes/WeaponLayout.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>

#include <blackout/HookGroup.hpp>
#include <blackout/Logger.hpp>
#include <blackout/Padding.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace blackout::display
{
    namespace
    {
        // The camera, as far as its projection goes (USA default.xbe).
        struct Camera
        {
            Padding<0x750> Unknown0;
            // The vertical field of view, in degrees, which the zoom's update sets.
            float FieldOfView;
            Padding<0x16A0 - 0x754> Unknown754;
            // The tangent of half the field of view, from which the culling planes are made.
            float CullingTangent;
        };

        static_assert(offsetof(Camera, FieldOfView) == 0x750 && offsetof(Camera, CullingTangent) == 0x16A0);

        // The view the particles are sized for, with the camera's field of view copied in.
        struct ParticleView
        {
            Padding<0x6C> Unknown0;
            float FieldOfView;
        };

        static_assert(offsetof(ParticleView, FieldOfView) == 0x6C);

        // The zoom's update stores the field of view, 70 degrees over the magnification, in
        // the camera in EAX, the weapon in ECX and the magnification in XMM0:
        // movss [eax+0x750], xmm1; mov ecx, [ecx+0xF0].
        constexpr game::CodeSite StoreView = { 0x001BB2D6, "F3 0F 11 88 50 07 00 00 8B 89 F0 00" };
        // The camera's update makes its culling planes from the tangent it just stored, the
        // camera in EBX: call ...; movaps xmm0, [eax]; movaps [esp+0x20], xmm0.
        constexpr game::CodeSite CullingPlanes = { 0x002034D6, "E8 ? ? ? ? 0F 28 00 0F 29 44 24 20" };
        // A particle's size on screen, its projection factor in XMM1 and the view in EAX:
        // mulss xmm0, xmm1; movss [esp+0xC], xmm0.
        constexpr game::CodeSite ParticleSize = { 0x0016DF4D, "F3 0F 59 C1 F3 0F 11 44 24 0C F3 0F" };

        constexpr float HalfRadians = std::numbers::pi_v<float> / 360.f;

        // The tangent's scale from the console's view to the setting's, which the options
        // menu changes while the game runs.
        std::atomic<float> s_Widening = 1.f;
        std::atomic<int> s_Degrees = ConsoleFieldOfView;

        // The view the zoom's update last stored, on the thread that updates the camera,
        // and how much wider than the game's it is.
        struct View
        {
            float FieldOfView = 0.f;
            float Widening = 1.f;
        };

        thread_local View s_View;

        void storeView(bjit::InstructionContext& context)
        {
            float& degrees = context.xmm(1).F32[0];
            const float zoom = context.xmm(0).F32[0];
            const auto* weapon = bjit::toPointer<const fixes::layout::WeaponInstance>(context.registerValue(bjit::Register::ECX));
            const float sight = weapon && weapon->Optics ? weapon->Optics->Zoom : 1.f;
            // Wide at the hip, the sight's own view once aimed down.
            const float hip = sight > 1.f ? std::clamp((sight - zoom) / (sight - 1.f), 0.f, 1.f) : 1.f;
            const float widening = std::lerp(1.f, s_Widening.load(std::memory_order_relaxed), hip);
            if (widening != 1.f)
            {
                degrees = std::atan(std::tan(degrees * HalfRadians) * widening) / HalfRadians;
            }
            s_View = { degrees, widening };
        }

        void widenCulling(bjit::InstructionContext& context)
        {
            auto* camera = bjit::toPointer<Camera>(context.registerValue(bjit::Register::EBX));
            if (camera->FieldOfView == s_View.FieldOfView)
            {
                camera->CullingTangent *= s_View.Widening;
            }
        }

        void sizeParticles(bjit::InstructionContext& context)
        {
            const auto* view = bjit::toPointer<const ParticleView>(context.registerValue(bjit::Register::EAX));
            if (view->FieldOfView == s_View.FieldOfView)
            {
                context.xmm(1).F32[0] /= s_View.Widening;
            }
        }
    }

    bool widenView(HookGroup& hooks)
    {
        constexpr std::array sites = { StoreView, CullingPlanes, ParticleSize };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "the field of view", sites))
        {
            return false;
        }
        hooks.hookInstruction(StoreView.Address, &storeView);
        hooks.hookInstruction(CullingPlanes.Address, &widenCulling);
        hooks.hookInstruction(ParticleSize.Address, &sizeParticles);
        return true;
    }

    void setFieldOfView(int degrees)
    {
        degrees = std::clamp(degrees, LeastFieldOfView, MostFieldOfView);
        if (s_Degrees.exchange(degrees) == degrees)
        {
            return;
        }
        s_Widening = std::tan(static_cast<float>(degrees) * HalfRadians) / std::tan(static_cast<float>(ConsoleFieldOfView) * HalfRadians);
        Logger::info("display: field of view {} degrees", degrees);
    }

    int fieldOfView() noexcept
    {
        return s_Degrees.load(std::memory_order_relaxed);
    }
}
