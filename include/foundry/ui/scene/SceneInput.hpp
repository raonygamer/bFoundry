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
        bool pressed(MenuAction action) const noexcept
        {
            return m_Pressed[index(action)];
        }

        bool held(MenuAction action) const noexcept
        {
            return m_Held[index(action)];
        }

        // Where the pointer is, in canvas units; none outside the picture.
        std::optional<Point> pointer() const noexcept
        {
            return m_Pointer;
        }

        bool pointerMoved() const noexcept
        {
            return m_PointerMoved;
        }

        // The left button went down.
        bool clicked() const noexcept
        {
            return m_Clicked;
        }

        bool pointerHeld() const noexcept
        {
            return m_PointerHeld;
        }

        // The wheel's notches, away from the user positive.
        std::int32_t wheel() const noexcept
        {
            return m_Wheel;
        }

        bool keyPressed(std::uint32_t key) const noexcept
        {
            return key < KeyCount && m_KeysPressed[key];
        }

        bool keyHeld(std::uint32_t key) const noexcept
        {
            return key < KeyCount && m_KeysHeld[key];
        }

        // What was typed this frame, while a scene wants text: Backspace as U'\b', Enter as
        // U'\r'.
        std::u32string_view text() const noexcept
        {
            return m_Text;
        }

        // Whether the player uses the keyboard and mouse, rather than a controller.
        bool keyboard() const noexcept
        {
            return m_Keyboard;
        }

        void consume(MenuAction action) noexcept
        {
            m_Pressed[index(action)] = false;
            m_Held[index(action)] = false;
        }

        void consumePointer() noexcept;
        // The keys and the text.
        void consumeKeys() noexcept;
        void consumeAll() noexcept;

    private:
        friend class InputSampler;

        static constexpr std::size_t index(MenuAction action) noexcept
        {
            return static_cast<std::size_t>(action);
        }

        std::array<bool, ActionCount> m_Pressed = {};
        std::array<bool, ActionCount> m_Held = {};
        std::optional<Point> m_Pointer;
        bool m_PointerMoved = false;
        bool m_Clicked = false;
        bool m_PointerHeld = false;
        std::int32_t m_Wheel = 0;
        std::bitset<KeyCount> m_KeysPressed;
        std::bitset<KeyCount> m_KeysHeld;
        std::u32string m_Text;
        bool m_Keyboard = true;
    };
}
