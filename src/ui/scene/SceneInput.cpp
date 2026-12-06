#include <foundry/ui/scene/SceneInput.hpp>

namespace foundry::ui::scene
{
    void SceneInput::consumePointer() noexcept
    {
        m_Pointer.reset();
        m_PointerMoved = false;
        m_Clicked = false;
        m_PointerHeld = false;
        m_Wheel = 0;
    }

    void SceneInput::consumeKeys() noexcept
    {
        m_KeysPressed.reset();
        m_KeysHeld.reset();
        m_Text.clear();
    }

    void SceneInput::consumeAll() noexcept
    {
        m_Pressed = {};
        m_Held = {};
        consumePointer();
        consumeKeys();
    }
}
