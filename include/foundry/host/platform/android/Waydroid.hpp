#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <span>

struct SDL_Gamepad;

/// Capabilities of the Waydroid container and its Linux host.
namespace foundry::host::platform::waydroid
{
    /// @return Whether Android is running in a Waydroid container.
    FOUNDRY_API bool IsActive() noexcept;

    /// Checks for the ARM64 bridge that clears Vulkan scratch and geometry device addresses.
    ///
    /// @return True for the affected translation version on x86-64 Waydroid.
    FOUNDRY_API bool HasBrokenAccelerationStructureBuilds() noexcept;

    /// Writes a USB DualSense output report when the host forwarded a separate output node.
    ///
    /// @param gamepad Connected Android input device.
    /// @param report SDL DualSense effects payload, without its USB report ID.
    /// @return Whether the controller accepted the complete report.
    FOUNDRY_API bool SendEffect(SDL_Gamepad* gamepad, std::span<const std::uint8_t> report);
}
