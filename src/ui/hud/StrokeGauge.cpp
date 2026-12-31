#include <foundry/ui/hud/StrokeGauge.hpp>
#include <foundry/ui/scene/NodeTree.hpp>

#include <foundry/ui/scene/Painter.hpp>

namespace foundry::ui::hud
{
    using namespace scene;

    static_assert(SizingComponent<StrokeGauge>, "StrokeGauge must draw and size its node: NodeTree finds it by these member functions' names");

    Point StrokeGauge::ContentSize(const NodeTree&) const
    {
        return Count == 0 ? Point() : Point{ static_cast<float>(Count - 1) * Pitch + Cell.X, Cell.Y };
    }

    void StrokeGauge::Draw(Painter& painter, Point) const
    {
        for (unsigned i = Lit; i < Count; ++i)
            painter.Fill(Figure, { static_cast<float>(i) * Pitch, 0.f }, { 1.f, 1.f }, SpentTint);
        const Point growth = Cell * ((LitScale - 1.f) * 0.5f);
        for (unsigned i = 0; i < Lit && i < Count; ++i)
            painter.Fill(Figure, Point{ static_cast<float>(i) * Pitch, 0.f } - growth, { LitScale, LitScale }, LitTint);
    }
}
