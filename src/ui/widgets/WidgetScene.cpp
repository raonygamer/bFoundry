#include <foundry/ui/widgets/WidgetScene.hpp>

#include <foundry/ui/scene/SceneManager.hpp>
#include <foundry/ui/widgets/Selectable.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace foundry::ui::widgets
{
    namespace
    {
        // How much more a step sideways counts than one along the direction, as the focus
        // looks for the nearest widget in a direction.
        constexpr float SidewaysWeight = 2.f;

        void run(const Selectable::Handler& handler, Widget& widget)
        {
            if (handler)
            {
                // A copy, as the handler may change what it is.
                const Selectable::Handler call = handler;
                call(widget);
            }
        }
    }

    WidgetScene::WidgetScene() :
        m_Root(std::make_shared<Widget>(Widget::Key{}, *this, nullptr, "root"))
    {
    }

    WidgetScene::~WidgetScene()
    {
        m_Root->forget();
        m_Components.clear();
    }

    Widget* WidgetScene::focused() const noexcept
    {
        Widget* const widget = m_Focus.get();
        return widget && !widget->destroyed() ? widget : nullptr;
    }

    void WidgetScene::focus(Widget* widget)
    {
        Widget* const previous = focused();
        if (previous == widget)
        {
            return;
        }
        m_Focus = widget ? widget->ref() : WidgetRef();
        if (previous)
        {
            if (Selectable* const was = selectable(previous))
            {
                run(was->OnBlur, *previous);
            }
        }
        if (widget)
        {
            if (Selectable* const now = selectable(widget))
            {
                run(now->OnFocus, *widget);
            }
        }
    }

    std::shared_ptr<Widget> WidgetScene::create(std::string name)
    {
        return std::make_shared<Widget>(Widget::Key{}, *this, nullptr, std::move(name));
    }

    void WidgetScene::enter()
    {
        if (!m_Built)
        {
            m_Built = true;
            arrange();
            build(*m_Root);
        }
        if (!focused())
        {
            arrange();
            m_Candidates.clear();
            selectables(*m_Root, m_Candidates);
            if (!m_Candidates.empty())
            {
                focus(m_Candidates.front());
            }
        }
    }

    void WidgetScene::update(const scene::FrameTime& time, scene::SceneInput& input)
    {
        step(time, input);
        arrange();
        // Those attached while these update run from the next frame.
        const std::size_t count = m_Components.size();
        for (std::size_t index = 0; index < count; ++index)
        {
            Component* const component = m_Components[index];
            if (component && component->Enabled && !component->m_Removed && !component->widget().destroyed())
            {
                component->update(time, input);
            }
        }
        navigate(input);
        if (m_Sweep)
        {
            m_Sweep = false;
            m_Root->sweep();
            std::erase(m_Components, nullptr);
        }
    }

    void WidgetScene::draw(scene::Painter& painter, const scene::FrameTime&)
    {
        arrange();
        m_Root->draw(painter);
    }

    void WidgetScene::registerComponent(Component& component)
    {
        m_Components.push_back(&component);
    }

    void WidgetScene::unregisterComponent(const Component& component) noexcept
    {
        const auto found = std::ranges::find(m_Components, &component);
        if (found != m_Components.end())
        {
            *found = nullptr;
        }
    }

    void WidgetScene::arrange()
    {
        Widget& root = *m_Root;
        root.Size = { manager() ? manager()->width() : 640.f, 480.f };
        root.Position = {};
        root.Anchor = {};
        root.Pivot = {};
        root.arrange({}, 1.f, { 1.f, 1.f, 1.f, 1.f }, true, root.Size);
    }

    Selectable* WidgetScene::selectable(Widget* widget) const noexcept
    {
        Selectable* const found = widget ? widget->component<Selectable>() : nullptr;
        return found && found->Enabled ? found : nullptr;
    }

    void WidgetScene::selectables(Widget& widget, std::vector<Widget*>& found) const
    {
        if (!widget.shown())
        {
            return;
        }
        if (selectable(&widget))
        {
            found.push_back(&widget);
        }
        for (std::size_t index = 0; index < widget.childCount(); ++index)
        {
            selectables(widget.child(index), found);
        }
    }

    Widget* WidgetScene::hit(scene::Point point) const
    {
        // Drawn last, on top.
        for (auto candidate = m_Candidates.rbegin(); candidate != m_Candidates.rend(); ++candidate)
        {
            if ((*candidate)->contains(point))
            {
                return *candidate;
            }
        }
        return nullptr;
    }

    void WidgetScene::navigate(scene::SceneInput& input)
    {
        using scene::MenuAction;
        m_Candidates.clear();
        selectables(*m_Root, m_Candidates);
        Widget* current = focused();
        if (current && std::ranges::find(m_Candidates, current) == m_Candidates.end())
        {
            focus(nullptr);
            current = nullptr;
        }
        // Built after it was pushed, or its focus destroyed or hidden: the first takes it.
        if (!current && !m_Candidates.empty())
        {
            current = m_Candidates.front();
            focus(current);
        }

        if (const std::optional<scene::Point> pointer = input.pointer(); pointer && (input.pointerMoved() || input.clicked()))
        {
            if (Widget* const over = hit(*pointer))
            {
                focus(over);
                current = over;
                if (input.clicked())
                {
                    run(selectable(over)->OnSelect, *over);
                }
                input.consumePointer();
            }
        }

        constexpr std::array directions = { MenuAction::Up, MenuAction::Down, MenuAction::Left, MenuAction::Right };
        for (const MenuAction direction : directions)
        {
            if (!input.pressed(direction) || m_Candidates.empty())
            {
                continue;
            }
            input.consume(direction);
            const Selectable* const from = selectable(current);
            const WidgetRef& named = direction == MenuAction::Up ? from->Up : direction == MenuAction::Down ? from->Down
                                                                          : direction == MenuAction::Left   ? from->Left
                                                                                                            : from->Right;
            Widget* next = named.get();
            if (!next || std::ranges::find(m_Candidates, next) == m_Candidates.end())
            {
                next = nullptr;
                const scene::Point origin = current->bounds().centre();
                float best = std::numeric_limits<float>::max();
                for (Widget* const candidate : m_Candidates)
                {
                    if (candidate == current)
                    {
                        continue;
                    }
                    const scene::Point offset = candidate->bounds().centre() - origin;
                    const bool vertical = direction == MenuAction::Up || direction == MenuAction::Down;
                    const float along = direction == MenuAction::Up ? -offset.Y : direction == MenuAction::Down ? offset.Y
                                                                              : direction == MenuAction::Left   ? -offset.X
                                                                                                                : offset.X;
                    const float sideways = std::fabs(vertical ? offset.X : offset.Y);
                    const float score = along + SidewaysWeight * sideways;
                    if (along > 0.5f && score < best)
                    {
                        best = score;
                        next = candidate;
                    }
                }
            }
            if (next)
            {
                focus(next);
                current = next;
            }
        }

        if (input.pressed(MenuAction::Confirm) && current)
        {
            input.consume(MenuAction::Confirm);
            run(selectable(current)->OnSelect, *current);
        }
        if (input.pressed(MenuAction::Back))
        {
            input.consume(MenuAction::Back);
            if (OnBack)
            {
                const std::function<void()> back = OnBack;
                back();
            }
            else
            {
                close();
            }
        }
    }
}
