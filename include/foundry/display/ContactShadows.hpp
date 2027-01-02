#pragma once

#include <foundry/black/ShadowList.hpp>
#include <foundry/graphics/Scene.hpp>
#include <foundry/host/render/Renderer.hpp>

#include <vector>

namespace foundry::display
{
    /// Collects visible ground receivers for a single depth-tested shadow draw.
    class FOUNDRY_API ContactShadows
    {
    public:
        /// Begin another list, retaining storage.
        void Clear() noexcept;
        /// @param shadow Contact point on a static unit.
        /// @param face Candidate triangle from the collision tree.
        void Add(const black::Shadow& shadow, const black::ShadowReceiver& face);
        /// @param shadow Contact on a moving surface with a local tangent plane.
        void Add(const black::Shadow& shadow);
        /// @param recorder Device recording this view.
        /// @param view Scene projection and raster size.
        /// @param draw Packaged shader pair and footprint texture.
        /// @return Number of submitted triangles.
        std::size_t Record(host::render::Renderer& recorder, const graphics::View& view, const host::render::DrawCall& draw) const;

    private:
        /// Projection centre is translated by the same bias as the receiver.
        struct Vertex
        {
            std::array<float, 3> Position;  ///< Biased world coordinates.
            std::array<float, 3> Footprint; ///< Centre X, Z and opacity.
        };

        std::vector<Vertex> vertices; ///< Fully owned snapshot in list order.
    };
}
