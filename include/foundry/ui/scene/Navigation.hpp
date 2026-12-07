#pragma once

#include <foundry/Export.hpp>

namespace foundry::ui::scene
{
    class Scene;
    class SceneInput;

    // Moves the scene's focus by what is left of the frame's input after its update, and
    // selects: the directions, Confirm, Back, and the pointer. Its tree laid out and
    // transformed first, as the pointer and the directions find its nodes where they were
    // last drawn. See docs/ui-scenes.md, "Focus and pointer".
    FOUNDRY_API void navigate(Scene& scene, SceneInput& input);
}
