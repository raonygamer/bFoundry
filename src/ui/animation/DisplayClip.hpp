#pragma once
#include <blackout/FlashClip.hpp>

namespace blackout::movie
{
    // Retail FVM PlaceObject commands carry a depth and an optional affine transform (flag 4).
    template <class Visitor>
    void visitPlacements(ClipHandle clip, unsigned limit, Visitor visit)
    {
        auto definition = character(clip);
        if (!definition || !definition->Frames)
            return;
        for (unsigned f = 0; f < definition->Count && f < limit; ++f)
        {
            const auto& frame = definition->Frames[f];
            for (unsigned i = 0; frame.Commands && i < frame.Count; ++i)
            {
                auto command = frame.Commands[i];
                if (command && command->Type == 3 && !visit(f, *command))
                    return;
            }
        }
    }
}
