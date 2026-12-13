#include <foundry/ui/scene/SceneInput.hpp>

namespace foundry::ui::scene
{
    void SceneInput::ConsumePointer() noexcept
    {
        pointer.reset();
        pointerMoved = false;
        clicked = false;
        pointerHeld = false;
        wheel = 0;
    }

    void SceneInput::ConsumeKeys() noexcept
    {
        keysPressed.reset();
        keysHeld.reset();
        text.clear();
    }

    void SceneInput::ConsumeAll() noexcept
    {
        pressed = {};
        held = {};
        ConsumePointer();
        ConsumeKeys();
    }
}
