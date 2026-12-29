#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>

/// Host services used by the runtime and its mods.
namespace foundry::host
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
    /// How far the player's camera is above their feet, in metres.
    inline constexpr float EyeHeight = 1.7f;

    /// Where the world's camera is and where it looks.
    struct FOUNDRY_API CameraView
    {
        std::array<float, 3> Position; ///< Eye position in world metres.
        std::array<float, 3> Forward;  ///< Viewing direction including pitch.

        /// Projects the view onto the ground.
        ///
        /// @return Character heading in radians about the vertical.
        float GetHeading() const noexcept;
        /// Projects a point ahead along the ground.
        ///
        /// @param distance Horizontal displacement in metres.
        /// @param height Absolute Y coordinate.
        /// @return World position, keeping the current horizontal coordinates for a near-vertical view.
        std::array<float, 3> Ahead(float distance, float height) const noexcept;
    };

    /// Detaches the mission camera while holding player controls still and hiding the viewmodel. The mouse turns,
    /// W A S D move, Space and Ctrl change height and Shift boosts speed.
    ///
    /// @note Hooks run on title threads after BLACK updates its camera. The display's viewmodel list draws at the
    ///       player, so it is omitted during flight.
    class FOUNDRY_API FreeCamera
    {
    public:
        /// Starts grounded. Flight stays still if either input service is absent.
        ///
        /// @param hostInput Borrowed keyboard, or null.
        /// @param inputControls Borrowed input capture and mouse source, or null.
        /// @param sceneHeld Optional predicate that pauses motion while a scene takes input.
        FreeCamera(foundry::host::Input* hostInput, input::Controls* inputControls, std::function<bool()> sceneHeld);
        /// Lands and releases any diverted controls.
        ~FreeCamera();
        /// Keeps control capture and hook callbacks on their original instance.
        FreeCamera(const FreeCamera&) = delete;
        /// Keeps control capture and hook callbacks on their original instance.
        FreeCamera& operator=(const FreeCamera&) = delete;

        /// Hooks the camera update and draw lists.
        ///
        /// @param hooks Registrations to remove before destroying this controller.
        /// @return False if the update, draw or required camera globals are unavailable.
        bool Install(HookGroup& hooks);

        /// Refreshes availability and input capture, landing if the world view leaves the player.
        ///
        /// @note Run once per frame on the title thread.
        void Frame();

        /// Checks the most recent frame's camera.
        ///
        /// @return True while the active view follows the player's camera.
        bool IsAvailable() const noexcept
        {
            return available.load(std::memory_order_relaxed);
        }

        /// Checks the flight request.
        ///
        /// @return True from takeoff until landing, including suspended movement.
        bool IsFlying() const noexcept
        {
            return flying.load(std::memory_order_relaxed);
        }

        /// Takes off from the current view or restores normal control.
        ///
        /// @param airborne True to enter flight, false to land.
        /// @return False when takeoff is requested without an available camera.
        bool SetFlying(bool airborne);

        /// Checks whether the item in the player's hands is left out of the view.
        ///
        /// @return True only when asked for, not during flight, which leaves it out as well.
        bool IsViewmodelHidden() const noexcept
        {
            return viewmodelHidden.load(std::memory_order_relaxed);
        }

        /// Draws or leaves out the item in the player's hands.
        ///
        /// @param hidden True to leave it out until shown again.
        void SetViewmodelHidden(bool hidden) noexcept
        {
            viewmodelHidden.store(hidden, std::memory_order_relaxed);
        }

        /// Reads the unboosted movement speed.
        ///
        /// @return Metres per second before Shift.
        float GetSpeed() const noexcept
        {
            return speed.load(std::memory_order_relaxed);
        }

        /// Clamps a finite speed to the flight limits.
        ///
        /// @param flightSpeed Metres per second, ignored if nonfinite.
        void SetSpeed(float flightSpeed) noexcept;

        /// Captures the world view in or out of flight.
        ///
        /// @return Current pose or no value without an active player camera and frame.
        static std::optional<CameraView> GetView();

    private:
        /// Monotonic time base for motion integration.
        using Clock = std::chrono::steady_clock;

        /// Locates the display camera targeting the active player view.
        ///
        /// @return Borrowed camera or null if unavailable or following a different target.
        static black::GameCamera* Find() noexcept;
        /// Updates the flight pose from elapsed time and replaces the camera transform.
        ///
        /// @param frame Live frame after the game's update.
        void Fly(black::CameraFrame& frame);

        foundry::host::Input* input;               ///< Borrowed physical key state, possibly absent.
        input::Controls* controls;                 ///< Borrowed controls used to divert the mouse and capture the pad.
        std::function<bool()> held;                ///< Optional scene input ownership query.
        std::atomic<bool> available = false;       ///< Whether takeoff was possible on the last frame.
        std::atomic<bool> flying = false;          ///< Whether the camera hook should replace the view.
        std::atomic<bool> suspended = false;       ///< Whether a scene is temporarily consuming motion.
        std::atomic<bool> viewmodelHidden = false; ///< Whether the item in hand is left out on the ground too.
        std::atomic<float> speed;                  ///< Base movement rate in metres per second.
        /// Raised as it takes off, so that the flight starts from the camera.
        std::atomic<std::uint32_t> takeoff = 0;
        /// The flight, on the camera's update's thread.
        std::uint32_t flight = 0;
        Clock::time_point lastStep;         ///< Time of the preceding camera update.
        std::array<float, 3> position = {}; ///< Flight coordinates in world metres.
        float yaw = 0.f;                    ///< Heading about the Y axis in radians.
        float pitch = 0.f;                  ///< Elevation above the horizontal in radians.
        /// Right-axis sign inherited from BLACK's matrix at takeoff.
        float hand = 1.f;
        float upSign = 1.f; ///< Sign preserving the original camera's vertical orientation.
    };
}
