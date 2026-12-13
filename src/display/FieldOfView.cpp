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
#include <numbers>

namespace foundry::display
{
    namespace
    {
        using black::Camera;
        using black::ParticleView;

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
        std::atomic<float> Widening = 1.f;
        std::atomic<int> Degrees = ConsoleFieldOfView;

        // The view the zoom's update last stored, on the thread that updates the camera,
        // and how much wider than the game's it is.
        struct View
        {
            float FieldOfView = 0.f;
            float Widening = 1.f;
        };

        thread_local View CurrentView;

        void OnStoreView(bjit::hook::InstructionContext& context)
        {
            float& degrees = context.GetXMM(1).F32[0];
            const float zoom = context.GetXMM(0).F32[0];
            const auto* weapon = bjit::guest::ToPointer<const black::WeaponInstance>(context.GetRegister(bjit::guest::Register::ECX));
            const float sight = weapon && weapon->Optics ? weapon->Optics->Zoom : 1.f;
            // Wide at the hip, the sight's own view once aimed down.
            const float hip = sight > 1.f ? std::clamp((sight - zoom) / (sight - 1.f), 0.f, 1.f) : 1.f;
            const float widening = std::lerp(1.f, Widening.load(std::memory_order_relaxed), hip);
            if (widening != 1.f)
            {
                degrees = std::atan(std::tan(degrees * HalfRadians) * widening) / HalfRadians;
            }
            CurrentView = { degrees, widening };
        }

        void WidenCulling(bjit::hook::InstructionContext& context)
        {
            auto* camera = bjit::guest::ToPointer<Camera>(context.GetRegister(bjit::guest::Register::EBX));
            if (camera->FieldOfView == CurrentView.FieldOfView)
            {
                camera->CullingTangent *= CurrentView.Widening;
            }
        }

        void SizeParticles(bjit::hook::InstructionContext& context)
        {
            const auto* view = bjit::guest::ToPointer<const ParticleView>(context.GetRegister(bjit::guest::Register::EAX));
            if (view->FieldOfView == CurrentView.FieldOfView)
            {
                context.GetXMM(1).F32[0] /= CurrentView.Widening;
            }
        }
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

    void SetFieldOfView(int degrees)
    {
        degrees = std::clamp(degrees, LeastFieldOfView, MostFieldOfView);
        if (Degrees.exchange(degrees) == degrees)
        {
            return;
        }
        Widening = std::tan(static_cast<float>(degrees) * HalfRadians) / std::tan(static_cast<float>(ConsoleFieldOfView) * HalfRadians);
        Logger::Info("display: field of view {} degrees", degrees);
    }

    int GetFieldOfView() noexcept
    {
        return Degrees.load(std::memory_order_relaxed);
    }
}
