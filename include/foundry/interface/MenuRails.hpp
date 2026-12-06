#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/animation/MenuFrame.hpp>

namespace foundry::interface
{
    // The front end's side panels share one rail artwork, a long upright stroke, which the
    // row selector's arms meet. Fitted to the widened display, an arm overshoots or falls
    // short of the rail it was authored against: it is scaled about its tick to end on
    // the rail.
    class FOUNDRY_API MenuRails
    {
    public:
        static void place(const ui::animation::MenuFrame& frame);
    };
}
