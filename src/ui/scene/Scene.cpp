#include <foundry/ui/scene/Scene.hpp>

#include <foundry/ui/scene/SceneManager.hpp>

#include "DrawList.hpp"

namespace foundry::ui::scene
{
    Scene::Scene() :
        m_Drawn(std::make_unique<DrawList>())
    {
    }

    Scene::~Scene() = default;

    void Scene::close()
    {
        if (m_Manager)
        {
            m_Manager->remove(*this);
        }
    }
}
