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

    // What the menus do, from the controller in use and the keyboard: the pad, the left stick
    // or the arrow keys; Confirm from A, Enter or Space; Back from B, the controller's Back,
    // Escape or Backspace; Start from Start.
    enum class MenuAction : std::uint8_t
    {
        Up,
        Down,
        Left,
        Right,
        Confirm,
        Back,
        Start,
        Count
    };

    // One frame's input, resolved once for the whole stack and handed down it from the top:
    // what a scene consumes is gone for the scenes below it.
    class FOUNDRY_API SceneInput
    {
    public:
        static constexpr std::size_t ActionCount = static_cast<std::size_t>(MenuAction::Count);
        // Keyboard keys by USB HID usage, as input::DesktopKeys names those below MouseKeys.
        static constexpr std::size_t KeyCount = 0x100;

        // Went down this frame, or repeats while held, as a direction does.
        bool Pressed(MenuAction action) const noexcept
        {
            return pressed[Index(action)];
        }

        bool Held(MenuAction action) const noexcept
        {
            return held[Index(action)];
        }

        // Where the pointer is, in canvas units; none outside the picture.
        std::optional<Point> GetPointer() const noexcept
        {
            return pointer;
        }

        bool IsPointerMoved() const noexcept
        {
            return pointerMoved;
        }

        // The left button went down.
        bool IsClicked() const noexcept
        {
            return clicked;
        }

        bool IsPointerHeld() const noexcept
        {
            return pointerHeld;
        }

        // The wheel's notches, away from the user positive.
        std::int32_t GetWheel() const noexcept
        {
            return wheel;
        }

        bool IsKeyPressed(std::uint32_t key) const noexcept
        {
            return key < KeyCount && keysPressed[key];
        }

        bool IsKeyHeld(std::uint32_t key) const noexcept
        {
            return key < KeyCount && keysHeld[key];
        }

        // What was typed this frame, while a scene wants text: Backspace as U'\b', Enter as
        // U'\r'.
        std::u32string_view GetText() const noexcept
        {
            return text;
        }

        // Whether the player uses the keyboard and mouse, rather than a controller.
        bool IsKeyboard() const noexcept
        {
            return keyboard;
        }

        void Consume(MenuAction action) noexcept
        {
            pressed[Index(action)] = false;
            held[Index(action)] = false;
        }

        void ConsumePointer() noexcept;
        // The keys and the text.
        void ConsumeKeys() noexcept;
        void ConsumeAll() noexcept;

    private:
        friend class InputSampler;

        static constexpr std::size_t Index(MenuAction action) noexcept
        {
            return static_cast<std::size_t>(action);
        }

        std::array<bool, ActionCount> pressed = {};
        std::array<bool, ActionCount> held = {};
        std::optional<Point> pointer;
        bool pointerMoved = false;
        bool clicked = false;
        bool pointerHeld = false;
        std::int32_t wheel = 0;
        std::bitset<KeyCount> keysPressed;
        std::bitset<KeyCount> keysHeld;
        std::u32string text;
        bool keyboard = true;
    };
}
