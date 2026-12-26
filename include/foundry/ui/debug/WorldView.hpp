#pragma once

#include <foundry/debug/CollisionScene.hpp>
#include <foundry/host/render/NativeVertex.hpp>
#include <foundry/ui/scene/Geometry.hpp>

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

    /// Draws physics geometry and the editors' outlines (GuideLayer) in the mission pass, before the first-person model and the HUD.
    class FOUNDRY_API WorldView
    {
    public:
        /// @param mission Live tools on the title thread.
        /// @param options Layer selections shared with the debug windows.
        WorldView(foundry::debug::MissionTools& mission, const WorldLayers& options);
        /// Detaches the draw observer before retiring the batch image.
        ~WorldView();
        /// Attaches the world draw only while a layer has something to show.
        void Update();

    private:
        /// Submits one depth-tested triangle batch to the current scene target.
        void Draw();
        foundry::debug::MissionTools& tools;                       ///< Title-thread mission services.
        const WorldLayers& layers;                                 ///< Layer settings owned by the workspace.
        std::vector<foundry::debug::BoxState> boxes;               ///< Reused solver snapshot.
        std::vector<foundry::host::render::NativeVertex> vertices; ///< Storage reused across frames.
        std::uint32_t white = 0;                                   ///< Solid texel for coloured lines.
        std::optional<hooks::OwnedHookGroup> observer;             ///< Removed at the next idle frame.
    };
}
