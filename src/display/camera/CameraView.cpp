#include "CameraView.hpp"
#include "CameraLens.hpp"
#include <blackout/Context.hpp>
#include <blackout/RasterView.hpp>
#include <blackout/RetailWeaponInstance.hpp>
#include <blackout/ServiceRef.hpp>
#include <optional>

namespace display
{
    namespace
    {
        // US game image. The camera copies its FOV into the particle viewport.
        struct GameCamera
        {
            static constexpr unsigned StoreFOV = 0x1BB2D6, UpdatePlanes = 0x2034D6;
            blackout::Padding<0x750> BeforeFOV;
            float FOV;
            blackout::Padding<0x16A0 - 0x754> BeforeTangent;
            float Tangent;
        };

        struct ParticleViewport
        {
            static constexpr unsigned ProjectSize = 0x16DF4D;
            blackout::Padding<0x6C> BeforeFOV;
            float FOV;
        };

        struct RenderList
        {
            static constexpr unsigned DrawSorted = 0x176F7A, Viewmodel = 5;
            blackout::Padding<0x18> Data;
        };

        struct SceneDisplay
        {
            static const blackout::GPointer<blackout::GPointer<SceneDisplay>> Current;
            blackout::Padding<0xCA6C> BeforeLists;
            RenderList First;
        };

        constexpr blackout::GPointer<blackout::GPointer<SceneDisplay>> SceneDisplay::Current{ 0x2D67F4 };
        static_assert(offsetof(SceneDisplay, First) == 0xCA6C && sizeof(RenderList) == 0x18);
        static_assert(offsetof(GameCamera, FOV) == 0x750 && offsetof(GameCamera, Tangent) == 0x16A0);
        static_assert(offsetof(ParticleViewport, FOV) == 0x6C);
        thread_local blackout::Projection s_Current{};
        std::optional<blackout::ServiceRef<blackout::RasterViews>> s_Views;
        blackout::GuestFunction s_Store{}, s_Planes{}, s_Particles{}, s_Draw{};

        void store(X86Context* cpu, std::uint8_t* base)
        {
            auto& fov = cpu->xmm[1].f[0];
            s_Current = { fov };
            const auto optics = blackout::GPointer<const retail::WeaponInstance>(cpu->ecx)->Optics;
            CameraLens::transform(cpu->xmm[0].f[0], optics ? optics->Zoom : 1.f, s_Current);
            fov = s_Current.FieldOfView;
            s_Store(cpu, base);
        }

        void planes(X86Context* cpu, std::uint8_t* base)
        {
            const blackout::GPointer<GameCamera> camera(cpu->ebx);
            if (camera->FOV == s_Current.FieldOfView)
                camera->Tangent *= s_Current.CullingScale;
            s_Planes(cpu, base);
        }

        void particles(X86Context* cpu, std::uint8_t* base)
        {
            const blackout::GPointer<const ParticleViewport> view(cpu->eax);
            if (view->FOV == s_Current.FieldOfView)
                cpu->xmm[1].f[0] /= s_Current.CullingScale;
            s_Particles(cpu, base);
        }

        void draw(X86Context* cpu, std::uint8_t* base)
        {
            blackout::RasterView view{};
            if (const auto display = *SceneDisplay::Current)
            {
                const auto first = display.address() + offsetof(SceneDisplay, First);
                if (cpu->esi >= first && (cpu->esi - first) % sizeof(RenderList) == 0)
                    view.Group = static_cast<unsigned>((cpu->esi - first) / sizeof(RenderList));
            }
            if (view.Group == RenderList::Viewmodel)
            {
                view.ScaleXY = s_Current.ModelScale;
                view.NearDepth = s_Current.ModelNearPlane;
            }
            const auto previous = (*s_Views)->exchange(view);
            s_Draw(cpu, base);
            (*s_Views)->exchange(previous);
        }
    }

    const blackout::Projection& CameraView::current()
    {
        return s_Current;
    }

    bool CameraView::start(const blackout::ModAPI& api)
    {
        return s_Views.emplace(api, blackout::RasterViewsService) &&
               api.registerHook(GameCamera::StoreFOV, store, &s_Store) &&
               api.registerHook(GameCamera::UpdatePlanes, planes, &s_Planes) &&
               api.registerHook(ParticleViewport::ProjectSize, particles, &s_Particles) &&
               api.registerHook(RenderList::DrawSorted, draw, &s_Draw);
    }

    void CameraView::stop()
    {
        s_Views.reset();
    }
}
