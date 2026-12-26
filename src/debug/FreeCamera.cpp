#include <foundry/debug/FreeCamera.hpp>

#include <foundry/black/Camera.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/input/desktop/DesktopKeys.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

#include <foundry/host/Input.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace foundry::debug
{
    namespace
    {
        constexpr float DefaultSpeed = 8.f;  ///< Starting flight speed in metres per second.
        constexpr float SlowestSpeed = 0.5f; ///< Lower limit on base speed in metres per second.
        constexpr float FastestSpeed = 80.f; ///< Upper limit on base speed in metres per second.
        constexpr float ShiftFactor = 4.f;   ///< Speed multiplier while Shift is held.
        /// Radians a count of the mouse turns.
        constexpr float MouseTurn = 0.0015f;
        /// Short of straight up and down, where the yaw would be lost.
        constexpr float MostPitch = 1.5533f;
        /// The longest step, so that a stall does not throw the camera.
        constexpr float LongestStep = 0.05f;
    }

    float CameraView::GetHeading() const noexcept
    {
        return std::atan2(Forward[0], Forward[2]);
    }

    std::array<float, 3> CameraView::Ahead(float distance, float height) const noexcept
    {
        const float length = std::hypot(Forward[0], Forward[2]);
        const float scale = length > 0.001f ? distance / length : 0.f;
        return { Position[0] + Forward[0] * scale, height, Position[2] + Forward[2] * scale };
    }

    FreeCamera::FreeCamera(foundry::host::Input* hostInput, input::Controls* inputControls, std::function<bool()> sceneHeld) :
        input(hostInput),
        controls(inputControls),
        held(std::move(sceneHeld)),
        speed(DefaultSpeed)
    {
    }

    FreeCamera::~FreeCamera()
    {
        SetFlying(false);
    }

    bool FreeCamera::Install(HookGroup& hooks)
    {
        if (!black::GameCamera::Update || !black::DrawList::Draw || !black::Display::Current || !black::Camera::Current)
        {
            Logger::Warn("debug: free camera disabled: camera update not found");
            return false;
        }
        hooks.HookFunction(black::GameCamera::Update, [this](auto& original, GPointer<black::GameCamera> camera)
        {
            original(camera);
            if (!IsFlying() || camera.Get() != Find())
            {
                return;
            }
            if (black::CameraFrame* const frame = camera->GetFrame())
            {
                Fly(*frame);
            }
        });
        // The weapon in hand is drawn where the player is, not where the camera flies.
        hooks.HookFunction(black::DrawList::Draw, [this](auto& original, GPointer<black::DrawList> list)
        {
            const black::Display* const display = IsFlying() || IsViewmodelHidden() ? black::Display::Get() : nullptr;
            if (display && list.Get() == &display->Viewmodel)
            {
                return;
            }
            original(list);
        });
        return true;
    }

    black::GameCamera* FreeCamera::Find() noexcept
    {
        black::Display* const display = black::Display::Current ? black::Display::Get() : nullptr;
        const black::Camera* const camera = black::Camera::Current ? black::Camera::Get() : nullptr;
        if (!display || !camera || camera->Active == 0 || display->Camera.Target.Get() != &camera->View)
        {
            return nullptr;
        }
        return &display->Camera;
    }

    std::optional<CameraView> FreeCamera::GetView()
    {
        const black::GameCamera* const camera = Find();
        const black::CameraFrame* const frame = camera ? camera->GetFrame() : nullptr;
        if (!frame)
        {
            return std::nullopt;
        }
        return CameraView{ .Position = frame->Local.Position.Direction, .Forward = frame->Local.Forward.Direction };
    }

    void FreeCamera::Frame()
    {
        const bool cameraFound = Find() != nullptr;
        available.store(cameraFound, std::memory_order_relaxed);
        suspended.store(held && held(), std::memory_order_relaxed);
        if (!cameraFound && IsFlying())
        {
            SetFlying(false);
        }
    }

    bool FreeCamera::SetFlying(bool airborne)
    {
        if (airborne && !IsAvailable())
        {
            return false;
        }
        if (flying.exchange(airborne, std::memory_order_relaxed) == airborne)
        {
            return true;
        }
        if (airborne)
        {
            takeoff.fetch_add(1, std::memory_order_relaxed);
        }
        if (controls)
        {
            controls->GetPorts().SetCaptured(input::ControllerPorts::Capturer::FreeCamera, airborne);
            controls->GetWindow().SetDiverted(airborne);
        }
        Logger::Info("debug: free camera {}", airborne ? "flying" : "landed");
        return true;
    }

    void FreeCamera::SetSpeed(float flightSpeed) noexcept
    {
        if (std::isfinite(flightSpeed))
        {
            speed.store(std::clamp(flightSpeed, SlowestSpeed, FastestSpeed), std::memory_order_relaxed);
        }
    }

    void FreeCamera::Fly(black::CameraFrame& frame)
    {
        black::CameraMatrix& local = frame.Local;
        const Clock::time_point now = Clock::now();
        if (const std::uint32_t latestTakeoff = takeoff.load(std::memory_order_relaxed); latestTakeoff != flight)
        {
            // From where the camera is, turned as it is.
            flight = latestTakeoff;
            lastStep = now;
            position = local.Position.Direction;
            const std::array<float, 3>& forward = local.Forward.Direction;
            const std::array<float, 3>& right = local.Right.Direction;
            yaw = std::atan2(forward[0], forward[2]);
            pitch = std::asin(std::clamp(forward[1], -1.f, 1.f));
            hand = std::cos(yaw) * right[0] - std::sin(yaw) * right[2] < 0.f ? -1.f : 1.f;
            upSign = hand * local.Up.Direction[1] < 0.f ? -1.f : 1.f;
            if (controls)
            {
                static_cast<void>(controls->GetWindow().TakeDiverted());
            }
        }
        const float step = std::clamp(std::chrono::duration<float>(now - lastStep).count(), 0.f, LongestStep);
        lastStep = now;
        const auto [turnX, turnY] = controls ? controls->GetWindow().TakeDiverted() : std::pair{ 0.f, 0.f };
        const bool controlled = input && input->IsFocused() && !suspended.load(std::memory_order_relaxed);
        if (controlled)
        {
            yaw -= hand * turnX * MouseTurn;
            pitch = std::clamp(pitch - turnY * MouseTurn, -MostPitch, MostPitch);
        }
        const float sinYaw = std::sin(yaw);
        const float cosYaw = std::cos(yaw);
        const float sinPitch = std::sin(pitch);
        const float cosPitch = std::cos(pitch);
        const float up = hand * upSign;
        local.Right.Direction = { hand * cosYaw, 0.f, -hand * sinYaw };
        local.Up.Direction = { -up * sinPitch * sinYaw, up * cosPitch, -up * sinPitch * cosYaw };
        local.Forward.Direction = { cosPitch * sinYaw, sinPitch, cosPitch * cosYaw };
        if (controlled)
        {
            const auto keyHeld = [this](input::KeyCode key)
            {
                return input->IsKeyHeld(static_cast<foundry::host::KeyPosition>(key)) ? 1.f : 0.f;
            };
            const float forward = keyHeld(input::keys::W) - keyHeld(input::keys::S);
            const float side = keyHeld(input::keys::D) - keyHeld(input::keys::A);
            const float vertical = keyHeld(input::keys::Space) - keyHeld(input::keys::LeftControl);
            const float boost = keyHeld(input::keys::LeftShift) != 0.f ? ShiftFactor : 1.f;
            const float distance = GetSpeed() * step * boost / std::max(1.f, std::sqrt(forward * forward + side * side + vertical * vertical));
            for (std::size_t axis = 0; axis < position.size(); axis++)
            {
                position[axis] += distance * (forward * local.Forward.Direction[axis] - side * local.Right.Direction[axis]);
            }
            position[1] += distance * vertical;
        }
        local.Position.Direction = position;
        frame.World.Right.Direction = local.Right.Direction;
        frame.World.Up.Direction = local.Up.Direction;
        frame.World.Forward.Direction = local.Forward.Direction;
        frame.World.Position.Direction = local.Position.Direction;
    }
}
