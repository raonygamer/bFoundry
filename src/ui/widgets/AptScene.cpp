#include <foundry/ui/widgets/AptScene.hpp>

#include <foundry/Runtime.hpp>

namespace foundry::ui::widgets
{
    AptScene::AptScene() :
        AptScene(runtime().pageScripts())
    {
    }

    AptScene::AptScene(PageScripts& scripts) :
        m_Scripts(scripts)
    {
        setHidesMenus(true);
    }
}
