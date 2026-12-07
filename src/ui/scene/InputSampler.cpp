#include <foundry/ui/scene/InputSampler.hpp>

#include <foundry/input/Controls.hpp>

#include <runner/Input.hpp>

#include <algorithm>
#include <initializer_list>

namespace foundry::ui::scene
{
    namespace
    {
        // A direction held repeats after RepeatDelay, then each RepeatInterval.
        constexpr float RepeatDelay = 0.4f;
        constexpr float RepeatInterval = 0.08f;
        // Past half the stick's travel.
        constexpr std::int32_t StickThreshold = 16384;
        // Past a quarter of an analog button's travel, as the ports count one held.
        constexpr std::uint8_t AnalogThreshold = 64;

        constexpr runner::KeyPosition Enter = 0x28;
        constexpr runner::KeyPosition Escape = 0x29;
        constexpr runner::KeyPosition Backspace = 0x2A;
        constexpr runner::KeyPosition Space = 0x2C;
        constexpr runner::KeyPosition Right = 0x4F;
        constexpr runner::KeyPosition Left = 0x50;
        constexpr runner::KeyPosition Down = 0x51;
        constexpr runner::KeyPosition Up = 0x52;
        constexpr runner::KeyPosition KeypadEnter = 0x58;

        constexpr std::size_t at(MenuAction action) noexcept
        {
            return static_cast<std::size_t>(action);
        }

        constexpr bool repeats(std::size_t action) noexcept
        {
            return action <= at(MenuAction::Right);
        }
    }

    std::array<bool, SceneInput::ActionCount> InputSampler::actionsHeld() const
    {
        std::array<bool, SceneInput::ActionCount> held = {};
        if (m_Controls)
        {
            const runner::ControllerPad pad = m_Controls->ports().activePad();
            const auto digital = [&pad](std::uint16_t bit)
            {
                return (pad.Buttons & bit) != 0;
            };
            held[at(MenuAction::Up)] = digital(runner::ControllerPad::DpadUp) || pad.LeftY > StickThreshold;
            held[at(MenuAction::Down)] = digital(runner::ControllerPad::DpadDown) || pad.LeftY < -StickThreshold;
            held[at(MenuAction::Left)] = digital(runner::ControllerPad::DpadLeft) || pad.LeftX < -StickThreshold;
            held[at(MenuAction::Right)] = digital(runner::ControllerPad::DpadRight) || pad.LeftX > StickThreshold;
            held[at(MenuAction::Confirm)] = pad.Analog[runner::ControllerPad::A] >= AnalogThreshold;
            held[at(MenuAction::Back)] = pad.Analog[runner::ControllerPad::B] >= AnalogThreshold || digital(runner::ControllerPad::Back);
            held[at(MenuAction::Start)] = digital(runner::ControllerPad::Start);
        }
        const auto key = [this](runner::KeyPosition position)
        {
            return m_Keys[position];
        };
        held[at(MenuAction::Up)] = held[at(MenuAction::Up)] || key(Up);
        held[at(MenuAction::Down)] = held[at(MenuAction::Down)] || key(Down);
        held[at(MenuAction::Left)] = held[at(MenuAction::Left)] || key(Left);
        held[at(MenuAction::Right)] = held[at(MenuAction::Right)] || key(Right);
        held[at(MenuAction::Confirm)] = held[at(MenuAction::Confirm)] || key(Enter) || key(KeypadEnter) || key(Space);
        held[at(MenuAction::Back)] = held[at(MenuAction::Back)] || key(Escape);
        return held;
    }

    SceneInput InputSampler::sample(float delta, float width, bool text)
    {
        SceneInput input;
        const bool focused = m_Input && m_Input->focused();

        // The keyboard.
        std::bitset<SceneInput::KeyCount> keys;
        if (focused)
        {
            for (std::size_t position = 1; position < SceneInput::KeyCount; ++position)
            {
                keys[position] = m_Input->keyHeld(static_cast<runner::KeyPosition>(position));
            }
        }
        const std::bitset<SceneInput::KeyCount> previousKeys = m_Fresh ? keys : m_Keys;
        m_Keys = keys;
        input.m_KeysHeld = keys;
        input.m_KeysPressed = keys & ~previousKeys;
        if (text && m_Input)
        {
            while (const std::optional<char32_t> character = m_Input->takeText())
            {
                input.m_Text.push_back(*character);
            }
        }

        // The menu actions; Backspace goes Back only while no text is typed.
        std::array<bool, SceneInput::ActionCount> held = actionsHeld();
        if (!text)
        {
            held[at(MenuAction::Back)] = held[at(MenuAction::Back)] || keys[Backspace];
        }
        for (std::size_t action = 0; action < held.size(); ++action)
        {
            const bool was = m_Fresh ? held[action] : m_Held[action];
            bool pressed = held[action] && !was;
            if (pressed)
            {
                m_Repeat[action] = RepeatDelay;
            }
            else if (held[action] && repeats(action))
            {
                m_Repeat[action] -= delta;
                if (m_Repeat[action] <= 0.f)
                {
                    pressed = true;
                    m_Repeat[action] = std::max(m_Repeat[action] + RepeatInterval, 0.f);
                }
            }
            input.m_Held[action] = held[action];
            input.m_Pressed[action] = pressed;
        }
        m_Held = held;

        // The pointer.
        bool button = false;
        if (m_Input)
        {
            if (const std::optional<std::array<float, 2>> pointer = m_Input->pointer())
            {
                input.m_Pointer = Point{ (*pointer)[0] * width, (*pointer)[1] * 480.f };
            }
            button = focused && (m_Input->mouseButtons() & static_cast<std::uint32_t>(runner::MouseButton::Left)) != 0;
        }
        input.m_PointerMoved = !m_Fresh && input.m_Pointer && input.m_Pointer != m_Pointer;
        input.m_Clicked = button && !m_Button && !m_Fresh;
        input.m_PointerHeld = button;
        m_Pointer = input.m_Pointer;
        m_Button = button;
        if (m_Controls)
        {
            const bool up = m_Controls->keys().held(input::keys::WheelUp);
            const bool down = m_Controls->keys().held(input::keys::WheelDown);
            input.m_Wheel = (up && !m_WheelUp ? 1 : 0) - (down && !m_WheelDown ? 1 : 0);
            m_WheelUp = up;
            m_WheelDown = down;
            input.m_Keyboard = m_Controls->device().keyboardActive();
        }

        m_AnythingHeld = keys.any() || button || std::ranges::any_of(held, [](bool value)
        {
            return value;
        });
        if (m_Controls && !m_AnythingHeld)
        {
            m_AnythingHeld = m_Controls->ports().pressed() >= 0;
        }
        m_Fresh = false;
        return input;
    }
}
