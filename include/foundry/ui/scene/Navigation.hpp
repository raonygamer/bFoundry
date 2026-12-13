#pragma once

#include <foundry/Export.hpp>

namespace foundry::ui::scene
{
    class Scene;
    class SceneInput;

    /// Handles Back, focus movement, pointer hits and confirmation after the scene's update.
    ///
    /// @param scene Scene whose nodes are already laid out and transformed for hit testing.
    /// @param input Remaining frame input, consumed as commands and hits are handled.
    /// @see docs/ui-scenes.md, Focus and pointer
    FOUNDRY_API void Navigate(Scene& scene, SceneInput& input);
}
