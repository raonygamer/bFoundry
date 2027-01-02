#include <foundry/display/FrameSetup.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/display/MaterialState.hpp>
#include <foundry/host/Context.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/render/FrameSurface.hpp>

#include <cmath>
#include <limits>

namespace foundry::display
{
    namespace
    {
        /// One direction or position in a camera frame.
        using Vector = std::array<float, 3>;

        /// @param camera Synchronized RenderWare camera.
        /// @return Whether this camera can begin an update.
        bool Drawable(const black::RenderCamera& camera) noexcept
        {
            if (!camera.Frame || !camera.Raster || !camera.Raster->Width || !camera.Raster->Height)
                return false;
            const auto& raster = *camera.Raster;
            constexpr auto Maximum = std::numeric_limits<std::int32_t>::max();
            return raster.Width <= Maximum && raster.Height <= Maximum && camera.FarPlane > camera.NearPlane && std::isfinite(camera.FarPlane) &&
                   camera.NearPlane >= 0.f && camera.Reciprocal[0] > 0.f && camera.Reciprocal[1] > 0.f &&
                   std::isfinite(camera.Reciprocal[0]) && std::isfinite(camera.Reciprocal[1]);
        }

        /// @param a First vector.
        /// @param b Second vector.
        /// @return Scalar product.
        float Dot(const Vector& a, const Vector& b) noexcept
        {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        }

        /// @param a First vector.
        /// @param b Second vector.
        /// @return Oriented normal.
        Vector Cross(const Vector& a, const Vector& b) noexcept
        {
            return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
        }
    }

    bool BuildCamera(black::CameraState& state, const black::RenderCamera& camera) noexcept
    {
        if (!Drawable(camera))
            return false;
        const auto& world = camera.Frame->World;
        const auto& position = world.Position.Direction;
        auto right = world.Right.Direction;
        auto up = world.Up.Direction;
        auto forward = world.Forward.Direction;

        // USA 0x32333F transposes orthonormal frames. A scaled parent requires the inverse basis.
        if ((world.Right.Flags & 3) != 3)
        {
            const auto normal = Cross(up, forward);
            const float determinant = Dot(right, normal);
            if (!std::isfinite(determinant) || determinant == 0.f)
                return false;
            forward = Cross(right, up);
            up = Cross(world.Forward.Direction, right);
            right = normal;
            const float inverse = 1.f / determinant;
            for (auto* axis : { &right, &up, &forward })
                for (auto& coordinate : *axis)
                    coordinate *= inverse;
        }

        // The title mirrors the lateral eye axis. Keep the logical viewport independent of resolution scaling.
        const auto& raster = *camera.Raster;
        state.Position = position;
        state.Viewport = { raster.X, raster.Y, static_cast<std::int32_t>(raster.Width), static_cast<std::int32_t>(raster.Height) };
        state.Depth = { 0.f, 1.f };
        state.WorldToView = { -right[0], up[0], forward[0], 0.f,
                              -right[1], up[1], forward[1], 0.f,
                              -right[2], up[2], forward[2], 0.f,
                              Dot(right, position), -Dot(up, position), -Dot(forward, position), 1.f };
        const bool parallel = camera.Mode == 2;
        const auto& scale = camera.Reciprocal;
        const float x = camera.Offset[0] * scale[0];
        const float y = camera.Offset[1] * scale[1];
        const float depth = (parallel ? 1.f : camera.FarPlane) / (camera.FarPlane - camera.NearPlane);
        const float bias = -camera.NearPlane * depth;
        state.ViewToClip = { scale[0], 0.f, 0.f, 0.f,
                             0.f, scale[1], 0.f, 0.f,
                             x, y, depth, parallel ? 0.f : 1.f,
                             -x, -y, bias, parallel ? 1.f : 0.f };
        for (std::size_t i = 0; i < 16; i += 4)
        {
            const auto& eye = state.WorldToView;
            const float z = eye[i + 2];
            const float w = eye[i + 3];
            state.WorldToClip[i] = eye[i] * scale[0] + (z - w) * x;
            state.WorldToClip[i + 1] = eye[i + 1] * scale[1] + (z - w) * y;
            state.WorldToClip[i + 2] = z * depth + w * bias;
            state.WorldToClip[i + 3] = parallel ? w : z;
        }
        state.ObjectToClip = state.WorldToClip;
        state.Identity = 1;
        state.Object = { { { 1.f, 0.f, 0.f }, 0 }, { { 0.f, 1.f, 0.f }, 0 }, { { 0.f, 0.f, 1.f }, 0 }, {} };

        // RenderWare has already transformed the culling planes at USA 0x2DA7B.
        state.Screen = { camera.Projection[0], camera.Projection[1], camera.Projection[2], camera.Projection[3] };
        state.Frustum[0] = camera.Planes[0].Equation;
        state.Frustum[1] = camera.Planes[1].Equation;
        for (std::size_t i = 0; i < 4; ++i)
            for (std::size_t j = 0; j < 4; ++j)
                state.Frustum[i + 2][j] = camera.Planes[j + 2].Equation[i];
        return true;
    }

    host::render::DisplayCurve SceneCurve(const black::Display& display) noexcept
    {
        // USA 0x176360 raises normalized input to the power at 0x2AB1EC, then scales by
        // (brightness + 1), the factor at 0x2AB1E8, the display gains in bytes and the fade.
        const float scale = (1.f + display.Brightness) * 2.2f * display.Fade / 255.f;
        const auto& gain = display.GammaGains;
        return { { gain[0] * scale, gain[1] * scale, gain[2] * scale }, 1.2f };
    }

    std::unique_ptr<hooks::OwnedHookGroup> InstallFrameSetup(host::Context& session)
    {
        auto* device = session.Direct3D;
        if (!device || !device->GetFrameSurface())
            return {};
        auto group = std::make_unique<hooks::OwnedHookGroup>(*session.Runner.Machine);
        if (!black::Display::SelectCamera || !group->HookFunction(black::Display::BeginFrame, [device](auto&, GPointer<black::Display> display, std::uint32_t camera)
        {
            black::Display::SelectCamera(display, camera);
            const auto curve = SceneCurve(*display);
            device->RecordFrame([&](auto& surface)
            {
                surface.SetCurve(curve);
            });
        }))
        {
            Logger::Error("graphics: native frame setup unavailable");
            return {};
        }
        // The RenderWare update synchronizes the frame before invoking its device callback.
        // Only the title's camera selection publishes a scene view. UI raster updates never replace it.
        if (!black::RenderCamera::Begin || !black::CameraState::Select ||
            !group->HookFunction(black::CameraState::Select, [](auto&, GPointer<black::CameraState> state, GPointer<const black::GameCamera> camera)
        {
            if (camera->Render)
                BuildCamera(*state, *camera->Render);
        }) ||
            !group->HookFunction(black::RenderCamera::Begin, [](auto&, std::uint32_t, GPointer<const black::RenderCamera> camera, std::uint32_t) -> std::uint32_t
        {
            return camera && Drawable(*camera);
        }))
        {
            Logger::Error("graphics: native camera setup unavailable");
            return {};
        }
        if (!MaterialState::Install(*group))
        {
            Logger::Error("graphics: native material cache unavailable");
            return {};
        }
        return group;
    }
}
