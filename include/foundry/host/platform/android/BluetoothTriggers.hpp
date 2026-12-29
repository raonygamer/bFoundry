#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <span>

struct SDL_Gamepad;

namespace foundry::host::platform::android
{
    /// Queues adaptive trigger output through Android's HID service.
    /// @param gamepad Controller selected by the game.
    /// @param report SDL DualSense effects without a transport header.
    /// @return True once an open Bluetooth device accepts the request for delivery.
    FOUNDRY_API bool SendBluetoothEffect(SDL_Gamepad* gamepad, std::span<const std::uint8_t> report);
}
