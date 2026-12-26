#include <foundry/ui/scene/InputSampler.hpp>

#include <foundry/input/Controls.hpp>

#include <foundry/host/Input.hpp>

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

        constexpr foundry::host::KeyPosition Enter = 0x28;       ///< USB usage for main keyboard confirmation.
        constexpr foundry::host::KeyPosition Escape = 0x29;      ///< USB usage for cancel.
        constexpr foundry::host::KeyPosition Backspace = 0x2A;   ///< USB usage for cancel outside text entry.
        constexpr foundry::host::KeyPosition Space = 0x2C;       ///< USB usage for the alternate confirmation key.
        constexpr foundry::host::KeyPosition Right = 0x4F;       ///< USB usage for navigating right.
        constexpr foundry::host::KeyPosition Left = 0x50;        ///< USB usage for navigating left.
        constexpr foundry::host::KeyPosition Down = 0x51;        ///< USB usage for navigating down.
        constexpr foundry::host::KeyPosition Up = 0x52;          ///< USB usage for navigating up.
        constexpr foundry::host::KeyPosition KeypadEnter = 0x58; ///< USB usage for numeric keypad confirmation.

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
            const foundry::host::ControllerPad pad = controls->GetPorts().GetActivePad();
            const auto digital = [&pad](std::uint16_t bit)
            {
                return (pad.Buttons & bit) != 0;
            };
            heldActions[At(MenuAction::Up)] = digital(foundry::host::ControllerPad::DpadUp) || pad.LeftY > StickThreshold;
            heldActions[At(MenuAction::Down)] = digital(foundry::host::ControllerPad::DpadDown) || pad.LeftY < -StickThreshold;
            heldActions[At(MenuAction::Left)] = digital(foundry::host::ControllerPad::DpadLeft) || pad.LeftX < -StickThreshold;
            heldActions[At(MenuAction::Right)] = digital(foundry::host::ControllerPad::DpadRight) || pad.LeftX > StickThreshold;
            heldActions[At(MenuAction::Confirm)] = pad.Analog[foundry::host::ControllerPad::A] >= AnalogThreshold;
            heldActions[At(MenuAction::Back)] = pad.Analog[foundry::host::ControllerPad::B] >= AnalogThreshold || digital(foundry::host::ControllerPad::Back);
            heldActions[At(MenuAction::Start)] = digital(foundry::host::ControllerPad::Start);
        }
        const auto key = [this](foundry::host::KeyPosition position)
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
                heldKeys[position] = input->IsKeyHeld(static_cast<foundry::host::KeyPosition>(position));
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
            leftHeld = (input->GetMouseButtons() & ~suppressed & static_cast<std::uint32_t>(foundry::host::MouseButton::Left)) != 0;
        }
        sampled.pointerMoved = !fresh && sampled.pointer && sampled.pointer != pointer;
        sampled.clicked = leftHeld && !button && !fresh;
        sampled.pointerHeld = leftHeld;
        pointer = sampled.pointer;
        button = leftHeld;
        if (controls)
        {
            sampled.wheel = controls->GetWindow().TakeWheel(true);
            sampled.keyboard = controls->GetDevice().IsKeyboardActive();
            if (controls->GetWindow().IsInputReserved())
            {
                sampled.ConsumePointer();
            }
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
