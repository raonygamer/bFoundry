#include <foundry/ui/scene/InputSampler.hpp>

#include <foundry/input/Controls.hpp>

#include <runner/Input.hpp>

#include <algorithm>
#include <initializer_list>

namespace foundry::ui::scene
{
    namespace
    {
        /// Seconds from a new directional press to its first repeat.
        constexpr float RepeatDelay = 0.4f;
        constexpr float RepeatInterval = 0.08f; ///< Seconds between subsequent directional repeats.
        /// Exclusive half-travel threshold for the left stick.
        constexpr std::int32_t StickThreshold = 16384;
        /// Minimum pressure for A or B, matching the controller ports.
        constexpr std::uint8_t AnalogThreshold = 64;

        constexpr runner::KeyPosition Enter = 0x28;       ///< USB usage for main keyboard confirmation.
        constexpr runner::KeyPosition Escape = 0x29;      ///< USB usage for cancel.
        constexpr runner::KeyPosition Backspace = 0x2A;   ///< USB usage for cancel outside text entry.
        constexpr runner::KeyPosition Space = 0x2C;       ///< USB usage for the alternate confirmation key.
        constexpr runner::KeyPosition Right = 0x4F;       ///< USB usage for navigating right.
        constexpr runner::KeyPosition Left = 0x50;        ///< USB usage for navigating left.
        constexpr runner::KeyPosition Down = 0x51;        ///< USB usage for navigating down.
        constexpr runner::KeyPosition Up = 0x52;          ///< USB usage for navigating up.
        constexpr runner::KeyPosition KeypadEnter = 0x58; ///< USB usage for numeric keypad confirmation.

        /// Maps a menu command into the sampled arrays.
        ///
        /// @param action Command to address.
        /// @return Zero-based command index.
        constexpr std::size_t At(MenuAction action) noexcept
        {
            return static_cast<std::size_t>(action);
        }

        /// Tests the repeat policy for a held command.
        ///
        /// @param action Index in the action array.
        /// @return True only for directional indices.
        constexpr bool Repeats(std::size_t action) noexcept
        {
            return action <= At(MenuAction::Right);
        }
    }

    std::array<bool, SceneInput::ActionCount> InputSampler::GetActionsHeld() const
    {
        std::array<bool, SceneInput::ActionCount> heldActions = {};
        if (controls)
        {
            const runner::ControllerPad pad = controls->GetPorts().GetActivePad();
            const auto digital = [&pad](std::uint16_t bit)
            {
                return (pad.Buttons & bit) != 0;
            };
            heldActions[At(MenuAction::Up)] = digital(runner::ControllerPad::DpadUp) || pad.LeftY > StickThreshold;
            heldActions[At(MenuAction::Down)] = digital(runner::ControllerPad::DpadDown) || pad.LeftY < -StickThreshold;
            heldActions[At(MenuAction::Left)] = digital(runner::ControllerPad::DpadLeft) || pad.LeftX < -StickThreshold;
            heldActions[At(MenuAction::Right)] = digital(runner::ControllerPad::DpadRight) || pad.LeftX > StickThreshold;
            heldActions[At(MenuAction::Confirm)] = pad.Analog[runner::ControllerPad::A] >= AnalogThreshold;
            heldActions[At(MenuAction::Back)] = pad.Analog[runner::ControllerPad::B] >= AnalogThreshold || digital(runner::ControllerPad::Back);
            heldActions[At(MenuAction::Start)] = digital(runner::ControllerPad::Start);
        }
        const auto key = [this](runner::KeyPosition position)
        {
            return keys[position];
        };
        heldActions[At(MenuAction::Up)] = heldActions[At(MenuAction::Up)] || key(Up);
        heldActions[At(MenuAction::Down)] = heldActions[At(MenuAction::Down)] || key(Down);
        heldActions[At(MenuAction::Left)] = heldActions[At(MenuAction::Left)] || key(Left);
        heldActions[At(MenuAction::Right)] = heldActions[At(MenuAction::Right)] || key(Right);
        heldActions[At(MenuAction::Confirm)] = heldActions[At(MenuAction::Confirm)] || key(Enter) || key(KeypadEnter) || key(Space);
        heldActions[At(MenuAction::Back)] = heldActions[At(MenuAction::Back)] || key(Escape);
        return heldActions;
    }

    SceneInput InputSampler::Sample(float delta, float width, bool text)
    {
        SceneInput sampled;
        const bool focused = input && input->IsFocused();

        // The keyboard.
        std::bitset<SceneInput::KeyCount> heldKeys;
        if (focused)
        {
            for (std::size_t position = 1; position < SceneInput::KeyCount; ++position)
            {
                heldKeys[position] = input->IsKeyHeld(static_cast<runner::KeyPosition>(position));
            }
        }
        const std::bitset<SceneInput::KeyCount> previousKeys = fresh ? heldKeys : keys;
        keys = heldKeys;
        sampled.keysHeld = heldKeys;
        sampled.keysPressed = heldKeys & ~previousKeys;
        if (text && input)
        {
            while (const std::optional<char32_t> character = input->TakeText())
            {
                sampled.text.push_back(*character);
            }
        }

        // The menu actions; Backspace goes Back only while no text is typed.
        std::array<bool, SceneInput::ActionCount> heldActions = GetActionsHeld();
        if (!text)
        {
            heldActions[At(MenuAction::Back)] = heldActions[At(MenuAction::Back)] || heldKeys[Backspace];
        }
        for (std::size_t action = 0; action < heldActions.size(); ++action)
        {
            const bool was = fresh ? heldActions[action] : held[action];
            bool pressed = heldActions[action] && !was;
            if (pressed)
            {
                repeat[action] = RepeatDelay;
            }
            else if (heldActions[action] && Repeats(action))
            {
                repeat[action] -= delta;
                if (repeat[action] <= 0.f)
                {
                    pressed = true;
                    repeat[action] = std::max(repeat[action] + RepeatInterval, 0.f);
                }
            }
            sampled.held[action] = heldActions[action];
            sampled.pressed[action] = pressed;
        }
        held = heldActions;

        // The pointer.
        bool leftHeld = false;
        if (focused)
        {
            if (const std::optional<std::array<float, 2>> cursor = input->GetPointer())
            {
                sampled.pointer = Point{ (*cursor)[0] * width, (*cursor)[1] * 480.f };
            }
            const std::uint32_t suppressed = controls ? controls->GetDevice().GetSuppressedButtons() : 0;
            leftHeld = (input->GetMouseButtons() & ~suppressed & static_cast<std::uint32_t>(runner::MouseButton::Left)) != 0;
        }
        sampled.pointerMoved = !fresh && sampled.pointer && sampled.pointer != pointer;
        sampled.clicked = leftHeld && !button && !fresh;
        sampled.pointerHeld = leftHeld;
        pointer = sampled.pointer;
        button = leftHeld;
        if (controls)
        {
            const bool up = controls->GetKeys().Held(input::keys::WheelUp);
            const bool down = controls->GetKeys().Held(input::keys::WheelDown);
            sampled.wheel = (up && !wheelUp ? 1 : 0) - (down && !wheelDown ? 1 : 0);
            wheelUp = up;
            wheelDown = down;
            sampled.keyboard = controls->GetDevice().IsKeyboardActive();
        }

        anythingHeld = heldKeys.any() || leftHeld || std::ranges::any_of(heldActions, [](bool value)
        {
            return value;
        });
        if (controls && !anythingHeld)
        {
            anythingHeld = controls->GetPorts().GetPressed() >= 0;
        }
        fresh = false;
        return sampled;
    }
}
