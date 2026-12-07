#include <foundry/ui/scene/Scene.hpp>

#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/SceneManager.hpp>
#include <foundry/ui/scene/components/Selectable.hpp>

#include <foundry/ui/scene/DrawList.hpp>

namespace foundry::ui::scene
{
    Scene::Scene() :
        m_Drawn(std::make_unique<DrawList>())
    {
        m_Nodes.add<CanvasScaler>(m_Nodes.root());
    }

    Scene::~Scene() = default;

    void Scene::focus(NodeID node)
    {
        if (node && (!m_Nodes.alive(node) || !m_Nodes.get<Selectable>(node)))
        {
            return;
        }
        const NodeID left = m_Focused;
        if (left == node)
        {
            return;
        }
        m_Focused = node;
        // Each looked up again, as the one before may have changed the tree.
        if (const Selectable* blurred = m_Nodes.alive(left) ? m_Nodes.get<Selectable>(left) : nullptr; blurred && blurred->OnBlur)
        {
            const std::function<void()> run = blurred->OnBlur;
            run();
        }
        if (m_Focused != node)
        {
            return;
        }
        if (const Selectable* taken = m_Nodes.alive(node) ? m_Nodes.get<Selectable>(node) : nullptr; taken && taken->OnFocus)
        {
            const std::function<void()> run = taken->OnFocus;
            run();
        }
    }

    void Scene::close()
    {
        if (m_Manager)
        {
            m_Manager->remove(*this);
        }
    }
}
