#pragma once

#include <foundry/display/GroundCover.hpp>

#include <memory>
#include <unordered_map>

namespace foundry::display
{
    /// Resident geometry shared by the title's main and secondary cameras.
    /// @note USA 0x173225 binds one vertex stream before iterating the mesh's indexed strips.
    class FOUNDRY_API MeshCache
    {
    public:
        /// @param renderer Device receiving uploads and ordered draws.
        /// @param tracker Physical writes shared with texture and placement tracking.
        MeshCache(host::render::Renderer& renderer, host::support::MemoryWatch& tracker) noexcept;
        /// Retire all remaining device copies.
        ~MeshCache();
        MeshCache(const MeshCache&) = delete;
        MeshCache& operator=(const MeshCache&) = delete;

        /// @param owner Scene provider holding the transform or skin palette.
        /// @param object Instance in the active view.
        /// @param mesh Title mesh in material order.
        /// @param draw Configured material, updated with stream zero.
        /// @return Number of submitted strips, zero on an invalid binding or a rejected batch.
        std::size_t Record(graphics::Provider& owner, graphics::Instance object, const black::DrawMesh& mesh, host::render::DrawCall& draw);
        /// @param mesh World-space geometry with no scene instance.
        /// @param draw Configured material, updated with stream zero.
        /// @return Number of submitted strips, zero on an invalid binding.
        std::size_t Record(const black::DrawMesh& mesh, host::render::DrawCall& draw);
        /// @param field Visibility and placement data for the first strip of a grass mesh.
        /// @param view Active world camera.
        /// @param light Brightness offset and scale.
        /// @param draw Ground material, updated with stream zero.
        /// @return Number of visible patches submitted.
        std::size_t RecordGround(const black::GrassField& field, const graphics::View& view, const std::array<float, 2>& light, host::render::DrawCall& draw);
        /// Retire meshes absent from both the current and previous frame.
        void EndFrame();

    private:
        struct Entry;
        /// @param mesh Borrowed title mesh.
        /// @param count Prefix of the strip list to prepare.
        /// @param draw Material receiving the vertex binding.
        /// @return Resident entry or null when no drawable sections remain.
        Entry* Bind(const black::DrawMesh& mesh, std::int32_t count, host::render::DrawCall& draw);

        host::render::Renderer& recorder;                                         ///< Device owning geometry.
        host::support::MemoryWatch& watch;                                        ///< Shared write observations.
        std::unordered_map<bjit::guest::Address, std::unique_ptr<Entry>> entries; ///< Keyed by strip array across resorting.
        std::vector<graphics::Section> sections;                                  ///< Reused for each scene submission.
        std::vector<host::render::IndexedDraw> ranges;                            ///< Reused for direct submissions.
    };
}
