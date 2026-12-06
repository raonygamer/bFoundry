#include <foundry/ui/scene/Scene.hpp>

#include <foundry/ui/scene/SceneManager.hpp>

namespace foundry::ui::scene
{
    Scene::~Scene() = default;

    void Scene::close()
    {
        if (m_Manager)
        {
            m_Manager->remove(*this);
        }
    }
}
