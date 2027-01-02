#pragma once

#include <foundry/Export.hpp>
#include <foundry/host/render/DrawTypes.hpp>

#include <array>
#include <cstdint>
#include <expected>
#include <memory>
#include <span>

namespace foundry::host::render
{
    class Renderer;
}

/// Native scene data shared by the title and rendering extensions.
namespace foundry::graphics
{
    /// A failed scene edit or submission. No sections are emitted for a rejected list.
    enum class Error : std::uint8_t
    {
        WrongPhase,      ///< Edit after sealing or draw outside a sealed frame and active pass.
        InvalidInstance, ///< The instance was released or belongs to another provider.
        InvalidPose,     ///< The joint count differs from the count at creation.
        InvalidView,     ///< Unknown, duplicate or missing view, invalid extent or too many views.
        InvalidBatch,    ///< Empty geometry, mixed index sources or scene bindings already in use.
        Capacity,        ///< No contiguous range remains for the pose.
        Unsupported      ///< The device cannot address a table of the requested size.
    };

    /// Scene operation result with a specific failure reason.
    /// @tparam T Value returned on success.
    template <typename T>
    using Result = std::expected<T, Error>;

    /// Three rows of a 3 by 4 transform applied to a column vector, with translation last in each row.
    struct Affine
    {
        std::array<float, 12> Rows = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 }; ///< Identity by default.
    };

    /// Snapshot of a rigid or skinned instance. The scene copies these matrices during the call.
    struct Pose
    {
        Affine World;                 ///< Object to world transform.
        std::span<const Affine> Skin; ///< Bind space to animated object space, empty for rigid instances.
        bool Teleport = false;        ///< Invalidate motion for the next rendered frame.
    };

    /// Stable instance identity. Reusing its storage never revives a released handle.
    struct Instance
    {
        std::uint32_t Slot = 0;       ///< Index of the first matrix.
        std::uint64_t Generation = 0; ///< Nonzero allocation identity.
    };

    /// One mesh section in authored drawing order.
    struct Section
    {
        Instance Object;               ///< Owner of the transform and optional joint palette.
        std::uint32_t Count = 0;       ///< Number of indices to draw.
        std::uint32_t FirstIndex = 0;  ///< Starting index in element units.
        std::int32_t VertexOffset = 0; ///< Base vertex added to each fetched index.
    };

    /// Column-major world to clip transform.
    using Projection = std::array<float, 16>;

    /// Linear atmospheric blend for the view. Matches the std140 structure in Fog.glsl.
    struct LinearFog
    {
        std::array<float, 3> Color = {};    ///< RGB in scene colour space.
        float Opacity = 0.f;                ///< Maximum fraction of fog colour, zero to disable.
        float Start = 0.f;                  ///< Clip-space Z at the start of the ramp, before perspective division.
        float Rate = 0.f;                   ///< Opacity increase per unit beyond Start.
        std::array<float, 2> Reserved = {}; ///< Padding to a whole shader vector.
    };

    static_assert(sizeof(LinearFog) == 32 && offsetof(LinearFog, Opacity) == 12 && offsetof(LinearFog, Start) == 16);

    /// Camera data for one stable view slot.
    struct View
    {
        std::uint64_t ID = 0;                                                 ///< Nonzero camera identity. A change at this slot resets its history.
        host::render::Extent Size;                                            ///< Raster extent used for history continuity.
        Projection Clip = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }; ///< Unjittered projection including the view transform.
        bool Cut = false;                                                     ///< Discard previous visibility and projection for this frame.
        LinearFog Fog = {};                                                   ///< Snapshot for both built-in and custom fragment programs.

        /// Compose a common local frame into this projection before sealing the view.
        /// Pass poses relative to that frame when drawing. Keep the view ID stable as the frame moves.
        /// @param localToWorld Parent transform shared by every instance in this view.
        /// @return A view in local coordinates with the same identity, extent and cut state.
        FOUNDRY_API View RelativeTo(const Affine& localToWorld) const noexcept;
    };

    /// Per-instance vertex uniform indexed by the shader's instance index.
    struct InstanceData
    {
        std::uint32_t Current;  ///< World matrix index in the storage table, followed by the joint palette.
        std::uint32_t Previous; ///< Previous world matrix index or Current on discontinuity.
        std::uint32_t Joints;   ///< Number of matrices following the world matrix.
        std::uint32_t History;  ///< One when both the camera and object have valid prior data.
    };

    /// Vertex uniform layout for one batch. Only the referenced prefix of Instances is uploaded.
    struct SceneUniforms
    {
        Projection Clip;                         ///< Current view.
        Projection PreviousClip;                 ///< Last consecutive view or Clip after a cut.
        std::array<InstanceData, 512> Instances; ///< Split larger lists without reordering.
    };

    struct MeshBuffers;
    struct MeshMaterial;
    struct MeshPrograms;
    class Provider;

    /// Recording-thread scene shared across providers. Each frame has an edit phase and one sealed snapshot.
    class FOUNDRY_API Scene
    {
    public:
        static constexpr std::uint32_t MaxViews = 32; ///< Independent visibility histories per frame.

        /// Reserves a bounded matrix arena. Device storage follows actual history demand.
        /// @param recorder Destination for uploads and batches. Must outlive this scene.
        /// @param matrices Capacity counting one matrix per world and one per joint.
        Scene(host::render::Renderer& recorder, std::uint32_t matrices);
        /// @param recorder Device receiving draws.
        /// @param matrices Bounded transform capacity.
        /// @param programs Shared mesh templates outliving the scene.
        Scene(host::render::Renderer& recorder, std::uint32_t matrices, MeshPrograms& programs);
        /// Retires storage in recording order after all providers have stopped.
        ~Scene();

        /// Upload changed ranges and freeze the frame for all views and passes.
        /// @param cameras Stable view slots for this frame, from one to MaxViews.
        /// @param history Whether any consumer needs previous transforms.
        /// @return Failure before sealing for invalid views, unsupported storage or a second seal.
        Result<void> Seal(std::span<const View> cameras, bool history);
        /// Return to editing after all views have recorded. Presenting the same image never advances this history.
        void EndFrame() noexcept;

    private:
        friend class Provider;
        /// Instance allocation, visibility and GPU table state owned by the recorder thread.
        struct Storage;
        std::unique_ptr<Storage> storage; ///< Shared arena and active view state.
    };

    /// Owner-bound editing and ordered rendering access for one title or mod lifetime.
    /// @note Keep the provider on the recording thread and destroy it before its scene.
    class FOUNDRY_API Provider
    {
    public:
        /// @param owner Scene shared with all other providers.
        explicit Provider(Scene& owner);
        /// Withdraw every instance of this provider. Already recorded draws retain their snapshots.
        ~Provider();
        /// The address of this scope identifies its owner throughout a load.
        Provider(const Provider&) = delete;
        /// A provider cannot switch owners.
        Provider& operator=(const Provider&) = delete;

        /// @param pose Initial transform and optional fixed-size skin.
        /// @return Fresh instance or an error outside editing or when out of space.
        Result<Instance> Spawn(const Pose& pose);
        /// Coalesces successive edits without overwriting the previous rendered pose.
        /// @param object Live instance of this owner.
        /// @param pose Replacement transform and palette with the original joint count.
        /// @return Failure on stale handles, changed joint counts or a sealed scene.
        Result<void> Update(Instance object, const Pose& pose);
        /// @param object Live instance of this owner.
        /// @return Failure on stale handles or a sealed scene.
        Result<void> Destroy(Instance object);

        /// Draw with the runtime's built-in materials and motion variants.
        /// @param view Camera slot in the sealed scene.
        /// @param mesh Resident interleaved geometry.
        /// @param material Typed inputs, defined in Mesh.hpp.
        /// @param sections Ordered sections with owned instances.
        /// @param bounds Optional world-space spheres in section order.
        /// @return Failure for unavailable templates, missing resources or invalid scene inputs.
        Result<void> DrawMesh(std::uint32_t view, const MeshBuffers& mesh, const MeshMaterial& material, std::span<const Section> sections, std::span<const host::render::DrawBounds> bounds = {});

        /// Draw an ordered list in the active pass. Consecutive equal sections use instancing.
        /// @param view Slot in the sealed view list.
        /// @param state Shared pipeline, raster state, vertex streams, index width and fragment resources.
        ///        Leave vertex uniforms, storage and inline indices empty for the scene.
        /// @param indices Persistent index buffer. The producer supplies valid geometry ranges.
        /// @param sections Borrowed sections belonging to this provider.
        /// @param bounds Optional world spheres for unculled sections, enclosing all animation and deformation.
        /// Supply an empty span for lists that already passed visibility testing.
        /// @return Failure outside a sealed pass, for an invalid view, conflicting bindings or stale instances.
        Result<void> Draw(std::uint32_t view, const host::render::DrawCall& state, host::render::BufferHandle indices, std::span<const Section> sections, std::span<const host::render::DrawBounds> bounds = {});

    private:
        Scene& scene; ///< Shared scene, borrowed until unload.
    };
}
