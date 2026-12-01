#pragma once
#include <blackout/FlashClip.hpp>
namespace blackout::movie
{
    // Retail FVM PlaceObject commands carry a depth and an optional affine transform (flag 4).
    template <class Visitor>
    void VisitPlacements(ClipHandle clip, unsigned limit, Visitor visit)
    {
        auto character = Character(clip);
        if (!character || !character->Frames)
            return;
        for (unsigned f = 0; f < character->Count && f < limit; ++f)
        {
            const auto& frame = character->Frames[f];
            for (unsigned i = 0; frame.Commands && i < frame.Count; ++i)
            {
                auto command = frame.Commands[i];
                if (command && command->Type == 3 && !visit(f, *command))
                    return;
            }
        }
    }
}
