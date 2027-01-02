#include "Check.hpp"

#include <foundry/black/Camera.hpp>
#include <foundry/display/FrameSetup.hpp>

#include <bjit/guest/Machine.hpp>

namespace foundry::host::tests
{
    namespace
    {
        /// The camera updates game projections while the native recorder owns its raster extent.
        const TestCase Camera("RenderWare views preserve culling and project mirrored, shifted and parallel cameras", []
        {
            bjit::guest::Machine machine;
            constexpr auto Base = 0x80000000u;
            if (machine.ReserveMemory(Base, Base + 65536, 65536) != Base || !machine.CommitMemory(Base, 4096))
            {
                RUNNER_CHECK(false);
                return;
            }
            const GPointer<black::CameraFrame> frame(Base);
            const GPointer<black::CameraRaster> raster(Base + 256);
            raster->X = -4;
            raster->Y = 8;
            raster->Width = 640;
            raster->Height = 480;
            frame->World = { { { 0, 0, 1 }, 3 }, { { 0, 1, 0 }, 0 }, { { -1, 0, 0 }, 0 }, { { 1, 2, 3 }, 0 } };
            black::RenderCamera camera = {};
            camera.Frame = frame;
            camera.Raster = raster;
            camera.Mode = 1;
            camera.NearPlane = 1.f;
            camera.FarPlane = 2.f;
            camera.Reciprocal = { 2.f, 4.f };
            camera.Offset = { 0.5f, -0.25f };
            camera.Planes[1].Equation = { 1.f, 2.f, 3.f, 4.f };
            camera.Planes[4].Equation = { 5.f, 6.f, 7.f, 8.f };
            camera.Projection[2].Direction = { 0.5f, 0.5f, 1.f };

            black::CameraState state = {};
            RUNNER_CHECK(display::BuildCamera(state, camera));
            RUNNER_CHECK(state.Identity && state.WorldToClip == state.ObjectToClip);
            RUNNER_CHECK(state.WorldToView[8] == -1.f && state.WorldToView[12] == 3.f && state.WorldToView[13] == -2.f && state.WorldToView[14] == 1.f);
            RUNNER_CHECK(state.WorldToClip[0] == -1.f && state.WorldToClip[1] == 1.f && state.WorldToClip[2] == -2.f && state.WorldToClip[3] == -1.f);
            RUNNER_CHECK(state.WorldToClip[12] == 6.f && state.WorldToClip[13] == -8.f && state.WorldToClip[14] == 0.f && state.WorldToClip[15] == 1.f);
            RUNNER_CHECK(state.Frustum[1] == camera.Planes[1].Equation && state.Frustum[3][2] == 6.f && state.Frustum[5][2] == 8.f);
            RUNNER_CHECK(state.Screen.Forward.Direction == camera.Projection[2].Direction);
            RUNNER_CHECK(state.Viewport[0] == -4 && state.Viewport[2] == 640 && state.Depth[1] == 1.f);

            camera.Mode = 2;
            frame->World.Right.Flags = 0;
            frame->World.Right.Direction[2] = 2.f;
            RUNNER_CHECK(display::BuildCamera(state, camera));
            RUNNER_CHECK(state.WorldToView[8] == -0.5f && state.WorldToClip[12] == 3.f);
            RUNNER_CHECK(state.ViewToClip[10] == 1.f && state.ViewToClip[11] == 0.f && state.ViewToClip[14] == -1.f && state.ViewToClip[15] == 1.f);
            const auto saved = state.WorldToClip;
            frame->World.Right.Direction = {};
            RUNNER_CHECK(!display::BuildCamera(state, camera));
            camera.FarPlane = camera.NearPlane;
            RUNNER_CHECK(!display::BuildCamera(state, camera) && state.WorldToClip == saved);
        });
    }
}
