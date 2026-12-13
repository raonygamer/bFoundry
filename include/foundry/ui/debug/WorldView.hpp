#pragma once

#include <foundry/debug/CollisionScene.hpp>
#include <foundry/ui/scene/Painter.hpp>

namespace foundry::debug
{
    class MissionTools;
}

namespace foundry::ui::debug
{
    /// Independent solver layers. The shared recorder supplies each visible layer at the same step.
    struct WorldLayers
    {
        bool Velocity = false;      ///< Displacement over the next quarter second.
        bool Contacts = false;      ///< Contact points and normals.
        bool Joints = false;        ///< Body centres linked by joints.
        std::size_t Ago = 0;        ///< Number of steps back in the recording.
        std::uint32_t Selected = 0; ///< Highlighted test box.
    };

    /// Projects solver observations and experimental shapes behind the debug windows.
    struct FOUNDRY_API WorldView
    {
        foundry::debug::MissionTools* Tools; ///< Borrowed title services.
        WorldLayers* Layers;                 ///< Selection shared with the tool windows.
        /// @param painter Scene drawing commands.
        /// @param size Logical screen extent.
        void Draw(scene::Painter& painter, scene::Point size) const;
    };
}
