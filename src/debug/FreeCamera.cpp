#include <foundry/debug/FreeCamera.hpp>

#include <foundry/black/Camera.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/input/desktop/DesktopKeys.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

#include <runner/Input.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace foundry::debug
{
    namespace
    {
        constexpr float DefaultSpeed = 8.f;
        constexpr float SlowestSpeed = 0.5f;
        constexpr float FastestSpeed = 80.f;
        constexpr float ShiftFactor = 4.f;
        // Radians a count of the mouse turns.
        constexpr float MouseTurn = 0.0015f;
        // Short of straight up and down, where the yaw would be lost.
        constexpr float MostPitch = 1.5533f;
        // The longest step, so that a stall does not throw the camera.
        constexpr float LongestStep = 0.05f;
    }

    float CameraView::heading() const noexcept
    {
        return std::atan2(Forward[0], Forward[2]);
    }

    std::array<float, 3> CameraView::ahead(float distance, float height) const noexcept
    {
        const float length = std::hypot(Forward[0], Forward[2]);
        const float scale = length > 0.001f ? distance / length : 0.f;
        return { Position[0] + Forward[0] * scale, height, Position[2] + Forward[2] * scale };
    }

    FreeCamera::FreeCamera(runner::Input* input, input::Controls* controls, std::function<bool()> held) :
        m_Input(input),
        m_Controls(controls),
        m_Held(std::move(held)),
        m_Speed(DefaultSpeed)
    {
    }

    FreeCamera::~FreeCamera()
    {
        setFlying(false);
    }

    bool FreeCamera::install(HookGroup& hooks)
    {
        if (!black::GameCamera::update || !black::DrawList::draw || !black::Display::current || !black::Camera::current)
        {
            Logger::warn("debug: free camera disabled: camera update not found");
            return false;
        }
        hooks.hookFunction(black::GameCamera::update, [this](auto& original, GPointer<black::GameCamera> camera)
        {
            original(camera);
            if (!flying() || camera.get() != find())
            {
                return;
            }
            if (black::CameraFrame* const frame = camera->frame())
            {
                fly(*frame);
            }
        });
        // The weapon in hand is drawn where the player is, not where the camera flies.
        hooks.hookFunction(black::DrawList::draw, [this](auto& original, GPointer<black::DrawList> list)
        {
            const black::Display* const display = flying() ? black::Display::get() : nullptr;
            if (display && list.get() == &display->Viewmodel)
            {
                return;
            }
            original(list);
        });
        return true;
    }

    black::GameCamera* FreeCamera::find() noexcept
    {
        black::Display* const display = black::Display::current ? black::Display::get() : nullptr;
        const black::Camera* const camera = black::Camera::current ? black::Camera::get() : nullptr;
        if (!display || !camera || camera->Active == 0 || display->Camera.Target.get() != &camera->View)
        {
            return nullptr;
        }
        return &display->Camera;
    }

    std::optional<CameraView> FreeCamera::view()
    {
        const black::GameCamera* const camera = find();
        const black::CameraFrame* const frame = camera ? camera->frame() : nullptr;
        if (!frame)
        {
            return std::nullopt;
        }
        return CameraView{ .Position = frame->Local.Position.Direction, .Forward = frame->Local.Forward.Direction };
    }

    void FreeCamera::frame()
    {
        const bool available = find() != nullptr;
        m_Available.store(available, std::memory_order_relaxed);
        m_Suspended.store(m_Held && m_Held(), std::memory_order_relaxed);
        if (!available && flying())
        {
            setFlying(false);
        }
    }

    bool FreeCamera::setFlying(bool flying)
    {
        if (flying && !available())
        {
            return false;
        }
        if (m_Flying.exchange(flying, std::memory_order_relaxed) == flying)
        {
            return true;
        }
        if (flying)
        {
            m_Takeoff.fetch_add(1, std::memory_order_relaxed);
        }
        if (m_Controls)
        {
            m_Controls->ports().setCaptured(input::ControllerPorts::Capturer::FreeCamera, flying);
            m_Controls->window().setDiverted(flying);
        }
        Logger::info("debug: free camera {}", flying ? "flying" : "landed");
        return true;
    }

    void FreeCamera::setSpeed(float speed) noexcept
    {
        if (std::isfinite(speed))
        {
            m_Speed.store(std::clamp(speed, SlowestSpeed, FastestSpeed), std::memory_order_relaxed);
        }
    }

    void FreeCamera::fly(black::CameraFrame& frame)
    {
        black::CameraMatrix& local = frame.Local;
        const Clock::time_point now = Clock::now();
        if (const std::uint32_t takeoff = m_Takeoff.load(std::memory_order_relaxed); takeoff != m_Flight)
        {
            // From where the camera is, turned as it is.
            m_Flight = takeoff;
            m_LastStep = now;
            m_Position = local.Position.Direction;
            const std::array<float, 3>& forward = local.Forward.Direction;
            const std::array<float, 3>& right = local.Right.Direction;
            m_Yaw = std::atan2(forward[0], forward[2]);
            m_Pitch = std::asin(std::clamp(forward[1], -1.f, 1.f));
            m_Hand = std::cos(m_Yaw) * right[0] - std::sin(m_Yaw) * right[2] < 0.f ? -1.f : 1.f;
            m_UpSign = m_Hand * local.Up.Direction[1] < 0.f ? -1.f : 1.f;
            if (m_Controls)
            {
                static_cast<void>(m_Controls->window().takeDiverted());
            }
        }
        const float step = std::clamp(std::chrono::duration<float>(now - m_LastStep).count(), 0.f, LongestStep);
        m_LastStep = now;
        const auto [turnX, turnY] = m_Controls ? m_Controls->window().takeDiverted() : std::pair{ 0.f, 0.f };
        const bool controlled = m_Input && m_Input->focused() && !m_Suspended.load(std::memory_order_relaxed);
        if (controlled)
        {
            m_Yaw -= m_Hand * turnX * MouseTurn;
            m_Pitch = std::clamp(m_Pitch - turnY * MouseTurn, -MostPitch, MostPitch);
        }
        const float sinYaw = std::sin(m_Yaw);
        const float cosYaw = std::cos(m_Yaw);
        const float sinPitch = std::sin(m_Pitch);
        const float cosPitch = std::cos(m_Pitch);
        const float up = m_Hand * m_UpSign;
        local.Right.Direction = { m_Hand * cosYaw, 0.f, -m_Hand * sinYaw };
        local.Up.Direction = { -up * sinPitch * sinYaw, up * cosPitch, -up * sinPitch * cosYaw };
        local.Forward.Direction = { cosPitch * sinYaw, sinPitch, cosPitch * cosYaw };
        if (controlled)
        {
            const auto held = [this](input::KeyCode key)
            {
                return m_Input->keyHeld(static_cast<runner::KeyPosition>(key)) ? 1.f : 0.f;
            };
            const float forward = held(input::keys::W) - held(input::keys::S);
            const float side = held(input::keys::D) - held(input::keys::A);
            const float vertical = held(input::keys::Space) - held(input::keys::LeftControl);
            const float boost = held(input::keys::LeftShift) != 0.f ? ShiftFactor : 1.f;
            const float distance = speed() * step * boost / std::max(1.f, std::sqrt(forward * forward + side * side + vertical * vertical));
            for (std::size_t axis = 0; axis < m_Position.size(); axis++)
            {
                m_Position[axis] += distance * (forward * local.Forward.Direction[axis] - side * local.Right.Direction[axis]);
            }
            m_Position[1] += distance * vertical;
        }
        local.Position.Direction = m_Position;
        frame.World.Right.Direction = local.Right.Direction;
        frame.World.Up.Direction = local.Up.Direction;
        frame.World.Forward.Direction = local.Forward.Direction;
        frame.World.Position.Direction = local.Position.Direction;
    }
}
