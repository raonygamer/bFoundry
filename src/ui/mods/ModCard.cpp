#include <foundry/ui/mods/ModCard.hpp>

#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

namespace foundry::ui::mods
{
    void ModCard::Draw(scene::Painter& painter, scene::Point size) const
    {
        using namespace scene;
        using screens::ShadedFromARGB;
        const Rect box = { 0.f, 0.f, size.X, size.Y };
        painter.Rectangle(box, ShadedFromARGB(Selected ? 0xEC07100E : 0xB20C1716));
        if (Selected)
        {
            if (Flash > 0.f)
                painter.Rectangle(box, Faded(screens::Shaded, Flash * .13f));
            for (const float x : { 0.f, size.X })
                for (const float y : { 0.f, size.Y })
                {
                    painter.Line({ x, y }, { x + (x == 0.f ? 14.f : -14.f), y }, screens::Shaded, 2.f);
                    painter.Line({ x, y }, { x, y + (y == 0.f ? 14.f : -14.f) }, screens::Shaded, 2.f);
                }
        }
    }
}
