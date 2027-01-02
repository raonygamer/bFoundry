#pragma once

#include <foundry/host/render/DrawTypes.hpp>

#include <runner/package/Path.hpp>

#include <vector>

namespace foundry::host::render
{
    class Renderer;
}

namespace foundry::display
{
    /// Scene draw templates sharing offline programs and vertex declarations.
    /// @note Draws borrow all shader handles. Modify per-draw bindings only under the recording lock.
    class FOUNDRY_API ScenePrograms
    {
    public:
        /// @param renderer Recorder owning the modules.
        /// @param shaders Package directory with precompiled stages.
        ScenePrograms(host::render::Renderer& renderer, const runner::package::Path& shaders);
        /// Retire each module exactly once, including stages shared between layouts.
        ~ScenePrograms();
        ScenePrograms(const ScenePrograms&) = delete;
        ScenePrograms& operator=(const ScenePrograms&) = delete;

        host::render::DrawCall Water;          ///< Projected reflection and optional caustics.
        host::render::DrawCall Sky;            ///< Procedural sky pipeline.
        host::render::DrawCall Shadows;        ///< Shared contact projection pipeline.
        host::render::DrawCall Decals;         ///< Atlas and packaged impact shaders.
        host::render::DrawCall Glass;          ///< Shared glass shaders.
        host::render::DrawCall Muzzle;         ///< Flash projection with the shared sprite fragment program.
        host::render::DrawCall Tracers;        ///< Sprites and beam shaders.
        host::render::ShaderHandle TintShader; ///< Full-screen colour filter.
        host::render::DrawCall Particles;      ///< Shared billboard shaders.
        host::render::DrawCall Sparks;         ///< Additive trail pipeline.
        host::render::DrawCall Ground;         ///< Ground-cover pipeline.
        host::render::DrawCall Reflective;     ///< Rigid surface with the weapon reflection map.
        host::render::DrawCall WeaponDraw;     ///< First-person skin.
        host::render::DrawCall Character;      ///< Animated lit mesh.
        host::render::DrawCall Color;          ///< Rigid vertex-coloured mesh.
        host::render::DrawCall Volume;         ///< Untextured light volume.
        host::render::DrawCall Surface;        ///< Rigid lit mesh.
        host::render::DrawCall Gloss;          ///< Lightmapped geometry with a projected highlight.
        host::render::DrawCall World;          ///< Pipeline for lightmapped world geometry.

    private:
        host::render::Renderer& recorder;                ///< Device outliving the programs.
        std::vector<host::render::ShaderHandle> modules; ///< Modules owned independently of pipeline aliases.
    };
}
