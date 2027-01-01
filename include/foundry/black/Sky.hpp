#pragma once

#include <foundry/black/DrawTexture.hpp>

#include <array>

namespace black
{
    /// Sky inputs shared by the level renderer and the secondary view at USA 0x179104.
    struct Sky
    {
        /// USA 0x173B80 clears all three texture cells before creating the dome and gradient target.
        FOUNDRY_API static GFunction<void()>::Resolved Initialize;
        /// USA 0x1EC010 receives the gradient tint in EAX and returns with a plain ret at 0x1EC414.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const std::array<float, 3>>>)>::Resolved Prepare;
        /// USA 0x1EB080 receives the sky tint in EAX. Both branches return without stack arguments.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const std::array<float, 3>>>)>::Resolved Draw;

        /// USA 0x156904 installs the gradient, cylindrical clouds and planar clouds in that order.
        FOUNDRY_API static GPointer<GPointer<const DrawTexture>>::Resolved Gradient;
        FOUNDRY_API static GPointer<GPointer<const DrawTexture>>::Resolved Clouds;   ///< Cylindrical layer selected at USA 0x170AE5.
        FOUNDRY_API static GPointer<GPointer<const DrawTexture>>::Resolved Overcast; ///< Planar layer selected at USA 0x170B4D.
        FOUNDRY_API static GPointer<const std::uint8_t>::Resolved Planar;            ///< Projection selector at USA 0x1EB0F6.
    };
}
