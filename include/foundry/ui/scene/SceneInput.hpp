#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <array>
#include <bitset>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace foundry::ui::scene
{
    class InputSampler;

    /// Commands resolved from the active controller and keyboard.
    enum class MenuAction : std::uint8_t
    {
        /// Move focus upward with the pad, stick or up arrow.
        Up,
        /// Move focus downward with the pad, stick or down arrow.
        Down,
        /// Move left with the pad, stick or left arrow.
        Left,
        /// Move right with the pad, stick or right arrow.
        Right,
        /// Select with A, Enter or Space.
        Confirm,
        /// Cancel with B, Back, Escape or Backspace outside text entry.
        Back,
        /// Press Start on the controller.
        Start,
        Count ///< Array bound excluded from input queries.
    };

    /// Carries a single frame's input from the top of the scene stack down. Consumed actions disappear for lower
    /// scenes.
    class FOUNDRY_API SceneInput
    {
    public:
        /// Number of sampleable actions, excluding the Count sentinel.
        static constexpr std::size_t ActionCount = static_cast<std::size_t>(MenuAction::Count);
        /// Keyboard keys by USB HID usage, as input::DesktopKeys names those below MouseKeys.
        static constexpr std::size_t KeyCount = 0x100;

        /// Checks for a new press or directional repeat.
        ///
        /// @param action Menu command other than Count.
        /// @return True for an unconsumed press this frame.
        bool Pressed(MenuAction action) const noexcept
        {
            return pressed[Index(action)];
        }

        /// Checks the current level of a command.
        ///
        /// @param action Menu command other than Count.
        /// @return True while down and unconsumed.
        bool Held(MenuAction action) const noexcept
        {
            return held[Index(action)];
        }

        /// Reads the cursor mapped to the fitted picture.
        ///
        /// @return Canvas coordinates or no value when unavailable or consumed.
        std::optional<Point> GetPointer() const noexcept
        {
            return pointer;
        }

        /// Checks for new cursor motion.
        ///
        /// @return True for a changed, present pointer after the initial sample.
        bool IsPointerMoved() const noexcept
        {
            return pointerMoved;
        }

        /// Detects a new primary click.
        ///
        /// @return True when the left button went down this frame.
        bool IsClicked() const noexcept
        {
            return clicked;
        }

        /// Checks for a continuing press or drag.
        ///
        /// @return True while the left button is down.
        bool IsPointerHeld() const noexcept
        {
            return pointerHeld;
        }

        /// Reads unconsumed wheel motion.
        ///
        /// @return Signed notches, positive away from the user.
        std::int32_t GetWheel() const noexcept
        {
            return wheel;
        }

        /// Checks a physical key for a down transition.
        ///
        /// @param key USB HID keyboard usage.
        /// @return True for a fresh press, false for an out-of-range key.
        bool IsKeyPressed(std::uint32_t key) const noexcept
        {
            return key < KeyCount && keysPressed[key];
        }

        /// Checks a physical key's current state.
        ///
        /// @param key USB HID keyboard usage.
        /// @return True while held, false for an out-of-range key.
        bool IsKeyHeld(std::uint32_t key) const noexcept
        {
            return key < KeyCount && keysHeld[key];
        }

        /// Reads the characters gathered while text entry was requested.
        ///
        /// @return A view until key consumption or sample destruction, with Backspace as `U'\b'` and Enter as
        ///         `U'\r'`.
        std::u32string_view GetText() const noexcept
        {
            return text;
        }

        /// Reads the active input device family.
        ///
        /// @return True for keyboard and mouse, false for a controller.
        bool IsKeyboard() const noexcept
        {
            return keyboard;
        }

        /// Removes both press and held state for a command from subsequent processing.
        ///
        /// @param action Menu command other than Count.
        void Consume(MenuAction action) noexcept
        {
            pressed[Index(action)] = false;
            held[Index(action)] = false;
        }

        /// Hides the cursor, motion, button and wheel from lower scenes.
        void ConsumePointer() noexcept;
        /// Clears raw key states and typed characters, leaving resolved actions intact.
        void ConsumeKeys() noexcept;
        /// Clears actions, pointer, keyboard and text before continuing down the stack.
        void ConsumeAll() noexcept;

    private:
        /// Allows the sampler to populate one frame before dispatch.
        friend class InputSampler;

        /// Maps a command to its position in the input arrays.
        ///
        /// @param action Menu command other than Count.
        /// @return Zero-based index without a range check.
        static constexpr std::size_t Index(MenuAction action) noexcept
        {
            return static_cast<std::size_t>(action);
        }

        /// Actions triggered this frame by a press or repeat.
        std::array<bool, ActionCount> pressed = {};
        /// Active commands remaining after consumption.
        std::array<bool, ActionCount> held = {};
        std::optional<Point> pointer;      ///< Optional cursor position in canvas units.
        bool pointerMoved = false;         ///< Whether the sampled cursor changed.
        bool clicked = false;              ///< Unconsumed primary button down transition.
        bool pointerHeld = false;          ///< Current primary button level.
        std::int32_t wheel = 0;            ///< Signed scroll motion for this frame.
        std::bitset<KeyCount> keysPressed; ///< Physical keys that went down since the preceding sample.
        std::bitset<KeyCount> keysHeld;    ///< Physical keys currently down.
        std::u32string text;               ///< Typed Unicode characters drained for this frame.
        bool keyboard = true;              ///< Whether keyboard and mouse prompts apply.
    };
}
