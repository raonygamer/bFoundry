#pragma once

#include <foundry/graphics/FilterGraph.hpp>

namespace foundry::graphics
{
    /// Colour after preceding layers at the same boundary.
    inline constexpr Identifier SceneColor = Identifier("foundry:scene_color");
    /// Depth from the current view, sampled without modifying the attachment.
    inline constexpr Identifier SceneDepth = Identifier("foundry:scene_depth");
    /// Optional motion image. Only live reads request it.
    inline constexpr Identifier SceneVelocity = Identifier("foundry:scene_velocity");

    /// Independent subgraph replacing scene colour after a named view.
    struct FilterLayer
    {
        Identifier After;                   ///< Supported boundary in the host schedule.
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

        /// May execute concurrently with scene callbacks. Use only immutable or independently synchronized data.
        /// Never call the renderer, access guest memory or register callbacks here.
        /// @param frame Current picture and layer.
        /// @param blocks Live passes in dependency order. Fill uniform storage without changing pass names.
        /// @return False to omit the layer for this picture.
        virtual bool Record(const FilterFrame& frame, std::span<FilterBlock> blocks);
    };

    /// Ordered graph registrations. Serialize registration, recording and withdrawal on the owner.
    class FOUNDRY_API FilterStack
    {
    public:
        /// @param renderer Recorder outliving these graphs.
        /// @param boundaries Supported points where colour, depth and requested motion are available.
        FilterStack(host::render::Renderer& renderer, std::span<const Identifier> boundaries);
        /// Drain independent recording before releasing any storage.
        ~FilterStack();

        /// @param source Borrowed until Detach returns.
        /// @param order Ascending layer priority. Ties follow registration order.
        /// @return Whether every graph was installed. Reject the entire registration on failure.
        bool Attach(FilterProvider& source, std::int32_t order = 0);
        /// @param source Wait for current recording and forget its graphs before unloading programs.
        void Detach(FilterProvider& source);
        /// @return Whether a reachable pass reads velocity.
        bool NeedsVelocity() const noexcept;
        /// @return Whether any provider is registered.
        bool IsEmpty() const noexcept;
        /// @param picture Admitted picture index.
        /// @param size Full scene dimensions.
        void Begin(std::uint64_t picture, host::render::Extent size);
        /// @param after Boundary just recorded.
        /// @param surface Current scene, with the main attachments active.
        void Apply(Identifier after, host::render::FrameSurface& surface);

    private:
        struct State;
        std::unique_ptr<State> state; ///< Ordered graphs and bounded recording worker.
    };
}
