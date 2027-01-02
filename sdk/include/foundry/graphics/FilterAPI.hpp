#pragma once

#include <foundry/Version.hpp>
#include <foundry/graphics/SceneTypes.hpp>

#include <span>

namespace foundry::graphics
{
    /// One filter output. Inputs may refer to scene images or another pass.
    struct FilterNode
    {
        Identifier Name;            ///< Output identity.
        Identifier Reads[4] = {};   ///< Samplers in binding order.
        std::uint32_t Fragment = 0; ///< Fragment program from Device.
        std::uint32_t Divisor = 1;  ///< Resolution divisor. Final output must be full size.
    };

    /// Uniforms borrowed from the module until the next invocation. Called on the filter worker.
    struct FilterUniforms
    {
        const void* Vertex = nullptr;   ///< Vertex bytes.
        std::uint32_t VertexSize = 0;   ///< Vertex byte count.
        const void* Fragment = nullptr; ///< Fragment bytes.
        std::uint32_t FragmentSize = 0; ///< Fragment byte count.
    };

    /// Optional per-picture callbacks for a single layer.
    struct FilterCallbacks
    {
        void* Object = nullptr;                                                        ///< Module state held until withdrawal.
        std::uint32_t (*Enabled)(void*, std::uint64_t, Identifier) noexcept = nullptr; ///< Picture and final output, queried before motion planning.
        /// Write uniforms for a reachable pass given the picture, scene extent and pass name.
        void (*Record)(void*, std::uint64_t, std::uint32_t, std::uint32_t, Identifier, FilterUniforms*) noexcept = nullptr;
    };

    /// Graph registration. The host copies all declarations during Attach.
    struct FilterAPI
    {
        static constexpr const char* Name = "foundry:filters";   ///< Colour processing.
        static constexpr foundry::Version Version = { 1, 0, 0 }; ///< Initial contract.
        void* Owner;                                             ///< Activation scope.
        /// Compile one layer at a schedule boundary.
        std::uint32_t (*Add)(void*, Identifier, Identifier, std::uint32_t, const FilterNode*, std::uint32_t, const FilterCallbacks*, std::int32_t) noexcept;

        /// @param after View boundary publishing colour.
        /// @param output Final node to display.
        /// @param vertex Vertex program from Device.
        /// @param nodes Pass declarations in any order.
        /// @param callbacks Borrowed callback owner and optional operations.
        /// @param order Relative order among siblings.
        /// @return Whether the graph was accepted.
        bool Attach(Identifier after, Identifier output, std::uint32_t vertex, std::span<const FilterNode> nodes, FilterCallbacks callbacks = {}, std::int32_t order = 0) const noexcept
        {
            return !nodes.empty() && nodes.size() <= UINT32_MAX && Add(Owner, after, output, vertex, nodes.data(), static_cast<std::uint32_t>(nodes.size()), &callbacks, order);
        }
    };
}
