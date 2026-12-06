#include <foundry/ui/widgets/Component.hpp>

#include <foundry/ui/widgets/Widget.hpp>

namespace foundry::ui::widgets
{
    Component::~Component() = default;

    WidgetScene& Component::scene() const noexcept
    {
        return m_Widget->scene();
    }
}
