#pragma once

#include <foundry/graphics/FilterGraph.hpp>
#include <foundry/graphics/FrameGraph.hpp>

namespace foundry::graphics
{
    /// Colour after preceding layers at the same boundary.
    inline constexpr Identifier SceneColor = Identifier("foundry:scene_color");
    /// Depth from the current view, sampled without modifying the attachment.
    inline constexpr Identifier SceneDepth = Identifier("foundry:scene_depth");
    /// Optional motion image. Only live reads request it.
    inline constexpr Identifier SceneVelocity = Identifier("foundry:scene_velocity");

    /// A host operation declares when its main scene attachments can be consumed.
    struct ScenePass
    {
        FramePass Node;              ///< Dependencies and input lifetime.
        bool PublishesColor = false; ///< Scene colour, depth and optional motion are live after this operation.
    };

    /// Subgraph replacing scene colour after a named operation.
    struct FilterLayer
    {
        Identifier After;                   ///< Scene colour producer or another layer output.
        Identifier Output;                  ///< Full-size result, also identifies this layer within the provider.
        host::render::ShaderHandle Vertex;  ///< Offline full-screen vertex program.
        std::span<const FilterPass> Passes; ///< Copied on registration.
        bool Dynamic = false;               ///< Record constants independently of scene submission.
    };

    /// Immutable inputs for recording a pass without touching title memory or the device.
    struct FilterFrame
    {
        std::uint64_t Picture;     ///< Monotonic admitted picture index.
        host::render::Extent Size; ///< Scene dimensions before the interface.
        Identifier Output;         ///< Selected layer result.
    };

    /// Runtime-owned constant storage retained across pictures.
    struct FilterBlock
    {
        Identifier Pass;                 ///< Live operation receiving these constants.
        std::vector<std::byte> Vertex;   ///< Vertex uniform bytes, empty for none.
        std::vector<std::byte> Fragment; ///< Fragment uniform bytes, empty for none.
    };

    /// Declaration and optional parallel recording of colour passes.
    class FOUNDRY_API FilterProvider
    {
    public:
        virtual ~FilterProvider() = default;
        /// @return Graphs in submission order. Declarations must remain valid through registration.
        virtual std::span<const FilterLayer> Describe() const = 0;

        /// Called on the recording thread before the renderer selects attachments. Keep this query cheap.
        /// @param picture Candidate picture index, which may repeat after a rejected frame.
        /// @param output Layer being considered.
        /// @return Whether to include the layer and its resource requirements in this picture.
        virtual bool IsEnabled(std::uint64_t picture, Identifier output) const;

        /// May execute concurrently with scene callbacks. Use only immutable or independently synchronized data.
        /// Never call the renderer, access guest memory or register callbacks here.
        /// @param frame Current picture and layer.
        /// @param blocks Live passes in dependency order. Fill uniform storage without changing pass names.
        virtual void Record(const FilterFrame& frame, std::span<FilterBlock> blocks);
    };

    /// Ordered graph registrations. Serialize registration, recording and withdrawal on the owner.
    class FOUNDRY_API FilterStack
    {
    public:
        /// @param renderer Recorder outliving these graphs.
        explicit FilterStack(host::render::Renderer& renderer);
        /// Drain independent recording before releasing any storage.
        ~FilterStack();

        /// @param passes Host operations for one variant. Add variants before registering providers.
        /// @param inputs Initialized attachments and history supplied by the host.
        /// @param outputs Required final resources or operations. Empty retains all.
        /// @return Whether the schedule compiled. Successful variants are numbered in declaration order.
        bool AddSchedule(std::span<const ScenePass> passes, std::span<const Identifier> inputs = {}, std::span<const Identifier> outputs = {});
        /// @param variant Host schedule selected for this picture.
        /// @param stage Live input lifetime.
        /// @return Host and registered operations in dependency order until the next registration change.
        std::span<const Identifier> GetStage(std::size_t variant, std::uint32_t stage) const noexcept;

        /// @param source Borrowed until Detach returns.
        /// @param order Ascending layer priority. Ties follow registration order.
        /// @return Whether every graph was installed. Reject the entire registration on failure.
        bool Attach(FilterProvider& source, std::int32_t order = 0);
        /// @param source Wait for current recording and forget its graphs before unloading programs.
        void Detach(FilterProvider& source);
        /// @param picture Candidate index before attachment selection.
        /// @param variant Active host schedule.
        /// @return Whether an enabled operation reads motion this picture.
        bool Admit(std::uint64_t picture, std::size_t variant);
        /// @return Whether any provider is registered.
        bool IsEmpty() const noexcept;
        /// @param size Actual scene dimensions for the admitted picture.
        void Begin(host::render::Extent size);
        /// @param output Scheduled layer output.
        /// @param surface Current scene, with the main attachments active.
        void Apply(Identifier output, host::render::FrameSurface& surface);

    private:
        struct State;
        std::unique_ptr<State> state; ///< Ordered graphs and bounded recording worker.
    };
}
