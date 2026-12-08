#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>

namespace runner
{
    class Input;
}

namespace black
{
    struct CameraFrame;
    struct GameCamera;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::input
{
    class Controls;
}

namespace foundry::debug
{
    // How far the player's camera is above their feet, in metres.
    inline constexpr float EyeHeight = 1.7f;

    // Where the world's camera is and where it looks.
    struct FOUNDRY_API CameraView
    {
        std::array<float, 3> Position;
        std::array<float, 3> Forward;

        // The direction it looks along the ground, in radians about the vertical, as the
        // game heads characters.
        float heading() const noexcept;
        // The point distance ahead of it along the ground, at height.
        std::array<float, 3> ahead(float distance, float height) const noexcept;
    };

    // Flies the world's camera away from the player in a mission: the mouse turns it, W, A, S
    // and D move it, Space and Ctrl raise and lower it and Shift speeds it up, while the
    // player's controls hold still and the weapon in hand is not drawn. It flies after the
    // camera's own update, which goes on. Its hooks run on the title's thread.
    class FOUNDRY_API FreeCamera
    {
    public:
        // input and controls may be null, without which it does not move; held says whether
        // a scene takes the input, while which it holds still.
        FreeCamera(runner::Input* input, input::Controls* controls, std::function<bool()> held);
        ~FreeCamera();
        FreeCamera(const FreeCamera&) = delete;
        FreeCamera& operator=(const FreeCamera&) = delete;

        // Hooks the camera's update and the display's lists: false where either is not found.
        bool install(HookGroup& hooks);

        // Each frame, on the title's thread: lands where the world's camera is not the
        // player's.
        void frame();

        // Whether the world's camera is the player's, which it can fly.
        bool available() const noexcept
        {
            return m_Available.load(std::memory_order_relaxed);
        }

        bool flying() const noexcept
        {
            return m_Flying.load(std::memory_order_relaxed);
        }

        // Takes off from where the camera is, or lands it back on the player; false where it
        // is not available.
        bool setFlying(bool flying);

        // In metres a second, before Shift's.
        float speed() const noexcept
        {
            return m_Speed.load(std::memory_order_relaxed);
        }

        void setSpeed(float speed) noexcept;

        // The world's camera's view, flying or not; none outside a mission.
        static std::optional<CameraView> view();

    private:
        using Clock = std::chrono::steady_clock;

        // The display's camera, while it looks through the player's.
        static black::GameCamera* find() noexcept;
        void fly(black::CameraFrame& frame);

        runner::Input* m_Input;
        input::Controls* m_Controls;
        std::function<bool()> m_Held;
        std::atomic<bool> m_Available = false;
        std::atomic<bool> m_Flying = false;
        std::atomic<bool> m_Suspended = false;
        std::atomic<float> m_Speed;
        // Raised as it takes off, so that the flight starts from the camera.
        std::atomic<std::uint32_t> m_Takeoff = 0;
        // The flight, on the camera's update's thread.
        std::uint32_t m_Flight = 0;
        Clock::time_point m_LastStep;
        std::array<float, 3> m_Position = {};
        float m_Yaw = 0.f;
        float m_Pitch = 0.f;
        // The signs of the camera's right and up axes, as the game's matrices are handed.
        float m_Hand = 1.f;
        float m_UpSign = 1.f;
    };
}
