#pragma once

#include <foundry/black/CasingList.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/graphics/Scene.hpp>

#include <vector>

namespace foundry::display
{
    /// Rigid mesh selected from one live or stationary cartridge slot.
    struct CasingDraw
    {
        black::DrawEntry Entry;    ///< Material and mesh references. The pose is supplied separately.
        graphics::Affine Pose;     ///< World placement independent of any temporary guest matrices.
        bjit::guest::Address Slot; ///< Identity in the casing pool.
    };

    /// Collect the two ordered groups at USA 0x173650, reusing the destination between frames.
    /// @param draws Output valid for the current recording.
    /// @param pool Live and settled casings.
    /// @param lighting Local character's lighting for moving surfaces.
    FOUNDRY_API void CollectCasings(std::vector<CasingDraw>& draws, const black::CasingList& pool, GPointer<const black::DrawLighting> lighting);
}
