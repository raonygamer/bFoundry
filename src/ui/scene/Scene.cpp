#include <foundry/ui/scene/Scene.hpp>

#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/SceneManager.hpp>
#include <foundry/ui/scene/components/Selectable.hpp>

#include <foundry/ui/scene/DrawList.hpp>

namespace foundry::ui::scene
{
    Scene::Scene() :
        drawn(std::make_unique<DrawList>())
    {
        nodes.Add<CanvasScaler>(nodes.GetRoot());
    }

    Scene::~Scene() = default;

    void Scene::Focus(NodeID node)
    {
        if (node && (!nodes.IsAlive(node) || !nodes.GetComponent<Selectable>(node)))
        {
            return;
        }
        const NodeID left = focused;
        if (left == node)
        {
            return;
        }
        focused = node;
        // Each looked up again, as the one before may have changed the tree.
        if (const Selectable* blurred = nodes.IsAlive(left) ? nodes.GetComponent<Selectable>(left) : nullptr; blurred && blurred->OnBlur)
        {
            const std::function<void()> run = blurred->OnBlur;
            run();
        }
        if (focused != node)
        {
            return;
        }
        if (const Selectable* taken = nodes.IsAlive(node) ? nodes.GetComponent<Selectable>(node) : nullptr; taken && taken->OnFocus)
        {
            const std::function<void()> run = taken->OnFocus;
            run();
        }
    }

    void Scene::Close()
    {
        if (manager)
        {
            manager->Remove(*this);
        }
    }
}
