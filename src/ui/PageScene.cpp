#include <foundry/ui/PageScene.hpp>

namespace foundry::ui
{
    PageScene::PageScene()
    {
        // The game's input reaches it through the front end; the stack's goes on below.
        setModal(false);
        OnBack = []
        {
        };
    }
}
