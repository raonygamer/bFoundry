#pragma once

#include <foundry/Export.hpp>
#include <foundry/Identifier.hpp>

#include <array>
#include <span>
#include <vector>

namespace foundry::graphics
{
    /// One ordered operation in a frame. A stage is the lifetime of a set of live inputs.
    struct FramePass
    {
        Identifier Name;                       ///< Unique operation name.
        std::array<Identifier, 4> After = {};  ///< Required producers. Empty slots are ignored.
        std::uint32_t Stage = 0;               ///< Earlier stages complete before later ones can start.
        std::array<Identifier, 4> Reads = {};  ///< Most recent versions consumed, including preserved attachments.
        std::array<Identifier, 4> Writes = {}; ///< New resource versions. Include the same name in Reads for an update.
    };

    /// Immutable traversal between successful edits. Compile outside frame submission.
    class FOUNDRY_API FrameGraph
    {
    public:
        /// @param passes Operations in resource version order. Explicit After edges can name later declarations.
        /// @param inputs Names and initialized resources available before the first stage.
        /// @param outputs Final resource versions or operations to retain. Empty keeps every operation.
        /// @return False for missing, duplicate or invalid names, cycles or a dependency on a later stage.
        /// A rejected edit preserves the previous schedule.
        bool Compile(std::span<const FramePass> passes, std::span<const Identifier> inputs = {}, std::span<const Identifier> outputs = {});

        /// @param stage Input lifetime to record.
        /// @return Names in dependency order, empty for an unused stage. Valid until the next successful edit.
        std::span<const Identifier> GetStage(std::uint32_t stage) const noexcept;

    private:
        /// Slice of the traversal recorded while one set of inputs is live.
        struct Range
        {
            std::uint32_t Stage; ///< Source lifetime.
            std::size_t Begin;   ///< First ordered operation.
            std::size_t Count;   ///< Number of operations in this lifetime.
        };

        std::vector<Range> stages;     ///< Only populated stages in ascending order.
        std::vector<Identifier> order; ///< Contiguous traversal with no lookup per operation.
    };
}
