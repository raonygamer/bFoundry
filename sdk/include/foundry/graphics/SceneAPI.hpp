#pragma once

#include <foundry/Version.hpp>
#include <foundry/graphics/SceneTypes.hpp>

#include <span>
#include <type_traits>

namespace foundry::graphics
{
    /// Geometry and material shared by a batch of indexed sections.
    struct Mesh
    {
        std::uint32_t Vertices = 0;                       ///< Geometry handle for the interleaved vertex stream.
        std::uint32_t Indices = 0;                        ///< Geometry handle for unsigned indices.
        std::uint32_t Base = 0;                           ///< Base image.
        std::uint32_t Light = 0;                          ///< Second image for lightmapped geometry.
        std::uint64_t Offset = 0;                         ///< Byte offset in Vertices.
        Shading Mode = Shading::VertexColor;              ///< Vertex format and shading program.
        MeshBlend Blend = MeshBlend::Opaque;              ///< Composition mode.
        std::uint8_t DepthWrite = 1;                      ///< Enable depth updates.
        std::uint8_t TwoSided = 0;                        ///< Disable back face rejection.
        std::uint8_t WideIndices = 0;                     ///< Select 32-bit indices instead of 16-bit.
        std::uint8_t Strip = 0;                           ///< Triangle strip instead of a list.
        float Scroll = 0;                                 ///< Base texture offset.
        float Lighting[16] = { 1, 1, 1, -1, 0, 0, 0, 1 }; ///< Tint, linear, square and cross terms.
    };

    /// Camera data borrowed for one callback.
    struct Camera
    {
        Identifier ID;         ///< Selected view.
        std::uint32_t Width;   ///< Raster width.
        std::uint32_t Height;  ///< Raster height.
        std::uint32_t Cut;     ///< History reset.
        const float* Clip;     ///< Column-major world to clip matrix.
        const float* FogColor; ///< Three RGB components.
        float Opacity;         ///< Fog weight.
        float Start;           ///< Fog start distance.
        float Rate;            ///< Fog gradient.
    };

    /// Pose edits before sealing. Each producer owns a separate set of instances per view.
    struct SceneUpdate
    {
        void* Owner; ///< Borrowed view scope.
        /// Create when generation is zero, update otherwise. Returns a zero generation on failure.
        Instance (*Set)(void*, Instance, const Affine*, const Affine*, std::uint32_t, std::uint32_t) noexcept;
        std::uint32_t (*Remove)(void*, Instance) noexcept; ///< Release one live instance.

        /// @param world Rigid object transform.
        /// @param skin Optional joint palette.
        /// @return New instance or a zero generation on failure.
        Instance Spawn(const Affine& world, std::span<const Affine> skin = {}) const noexcept
        {
            return skin.size() <= UINT32_MAX ? Set(Owner, {}, &world, skin.data(), static_cast<std::uint32_t>(skin.size()), 1) : Instance{};
        }

        /// @param object Previously spawned instance.
        /// @param world New transform.
        /// @param skin New palette with the original joint count.
        /// @param teleport Reset this instance's motion history.
        /// @return True if the edit succeeded.
        bool Update(Instance object, const Affine& world, std::span<const Affine> skin = {}, bool teleport = false) const noexcept
        {
            return object.Generation && skin.size() <= UINT32_MAX && Set(Owner, object, &world, skin.data(), static_cast<std::uint32_t>(skin.size()), teleport).Generation;
        }

        /// @param object Instance in this scope.
        /// @return Whether the instance was released.
        bool Destroy(Instance object) const noexcept
        {
            return Remove(Owner, object) != 0;
        }
    };

    /// Recording after all producers have finished editing the view.
    struct SceneDraw
    {
        void* Owner; ///< Borrowed view scope.
        /// Submit a contiguous batch. The recorder consumes all sections during the call.
        std::uint32_t (*Submit)(void*, const Mesh*, const Section*, std::uint32_t) noexcept;

        /// @param mesh Uploaded geometry and material.
        /// @param sections Ordered draw ranges.
        /// @return Whether the recorder accepted this batch.
        bool DrawMesh(const Mesh& mesh, std::span<const Section> sections) const noexcept
        {
            return !sections.empty() && sections.size() <= UINT32_MAX && Submit(Owner, &mesh, sections.data(), static_cast<std::uint32_t>(sections.size()));
        }
    };

    /// Synchronous callbacks in the producer's own library. Never reenter the recorder.
    struct SceneCallbacks
    {
        void* Object;                                                       ///< Valid until withdrawal.
        void (*Prepare)(void*, const SceneUpdate*, const Camera*) noexcept; ///< Pose edits.
        void (*Record)(void*, const SceneDraw*, const Camera*) noexcept;    ///< Draw submission.
    };

    /// Scene registration during startup. BLACK records at order zero.
    struct SceneAPI
    {
        static constexpr const char* Name = "foundry:scene";     ///< Scene registration service.
        static constexpr foundry::Version Version = { 2, 0, 0 }; ///< Plain callback tables.
        void* Owner;                                             ///< Activation scope.
        /// Copy callbacks and view selection during registration.
        std::uint32_t (*Add)(void*, const SceneCallbacks*, std::int32_t, const Identifier*, std::uint32_t) noexcept;

        /// @param producer Module-owned object retained until unload.
        /// @param order Relative to BLACK.
        /// @param views Empty selects the viewmodel.
        /// @return Whether registration succeeded.
        template <class T>
        bool Attach(T& producer, std::int32_t order = 0, std::span<const Identifier> views = {}) const noexcept
        {
            const SceneCallbacks callbacks = { &producer, Prepare<T>, Record<T> };
            return views.size() <= UINT32_MAX && Add(Owner, &callbacks, order, views.data(), static_cast<std::uint32_t>(views.size()));
        }

    private:
        /// @param object Module-owned producer.
        /// @param update Borrowed editing commands.
        /// @param camera Active view.
        template <class T>
        static void Prepare(void* object, const SceneUpdate* update, const Camera* camera) noexcept
        {
            static_assert(noexcept(static_cast<T*>(object)->Prepare(*update, *camera)));
            static_cast<T*>(object)->Prepare(*update, *camera);
        }

        /// @param object Module-owned producer.
        /// @param draw Borrowed submission commands.
        /// @param camera Active view.
        template <class T>
        static void Record(void* object, const SceneDraw* draw, const Camera* camera) noexcept
        {
            static_assert(noexcept(static_cast<T*>(object)->Record(*draw, *camera)));
            static_cast<T*>(object)->Record(*draw, *camera);
        }
    };
}
