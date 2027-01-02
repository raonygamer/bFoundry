#pragma once

#include <foundry/Identifier.hpp>
#include <foundry/host/render/FrameSurface.hpp>

#include <memory>

namespace foundry::graphics
{
    /// An external colour image, bound in declaration order.
    struct FilterInput
    {
        Identifier Name; ///< Unique image name in this graph.
        /// Zero preserves the input. A positive scale divisor permits reuse after the last read.
        /// A result with no reads of this image can use it immediately as scratch.
        /// Supply a distinct, writable target of that size and the surface format when used.
        std::uint32_t ReuseDivisor = 0;
    };

    /// A full-screen triangle producing one named colour image.
    struct FilterPass
    {
        Identifier Name;                                                        ///< Unique output name in this graph.
        std::array<Identifier, host::render::binding::TextureSlots> Reads = {}; ///< Texture slots, empty for unused slots.
        host::render::ShaderHandle Fragment;                                    ///< Borrowed offline program.
        std::uint32_t Divisor = 1;                                              ///< Divide both scene dimensions, rounding down to at least one pixel.
    };

    /// Constants for one draw, copied by the recorder.
    struct FilterParameters
    {
        host::render::UniformData Vertex = {};   ///< Vertex block.
        host::render::UniformData Fragment = {}; ///< Fragment block.
    };

    /// Bindings for immediate or deferred recording of a compiled schedule.
    struct FilterRun
    {
        Identifier Output;                                  ///< Selected result.
        host::render::ShaderHandle Vertex;                  ///< Shared triangle generator.
        std::span<const host::render::TargetHandle> Inputs; ///< Supply each live import at its declared index.
        std::span<const FilterParameters> Parameters;       ///< One block per declared pass, or empty for no uniforms.
        host::render::TargetHandle Destination = {};        ///< Empty selects the current scene with its depth and auxiliary attachments.
        host::render::Extent Size = {};                     ///< Reference extent for Prepare or an explicit destination.
        host::render::BlendState Blend = {};                ///< Applied only to the selected result.
        bool Replace = false;                               ///< Overwrite colour on a separate attachment, preserving scene depth and motion.
    };

    /// Compiled colour dependencies with transient attachments shared across successive runs.
    /// @note Serialize edits, recording and retirement of each graph. Shader handles
    /// must outlive the installed plan. An explicit destination must match the result extent and format.
    class FOUNDRY_API FilterGraph
    {
    public:
        /// @param renderer Recorder outliving the graph.
        explicit FilterGraph(host::render::Renderer& renderer) noexcept;
        /// Release the compiled schedules.
        ~FilterGraph();
        FilterGraph(const FilterGraph&) = delete;
        FilterGraph& operator=(const FilterGraph&) = delete;

        /// Compile a schedule for each selectable output, excluding unrelated work.
        /// @param inputs External images in binding order.
        /// @param passes Declarations in parameter order, independent of execution order.
        /// @param outputs Results that Record can select.
        /// @return False for ambiguous or missing names, cycles, missing programs, invalid scales
        /// or no outputs. A rejected edit leaves the installed schedules intact.
        bool Compile(std::span<const FilterInput> inputs, std::span<const FilterPass> passes, std::span<const Identifier> outputs);
        /// @param output Selected result.
        /// @param input Index in the external binding list.
        /// @return Whether the selected plan requires this binding, including disposable scratch.
        bool Reads(Identifier output, std::size_t input) const noexcept;

        /// @param output Selected result.
        /// @return Live pass indices in dependency order until the next successful edit.
        std::span<const std::size_t> GetOrder(Identifier output) const noexcept;

        /// Build the draw stream independently of the recorder. Serialise access to this graph.
        /// @param run Selected output with an explicit Size and empty Inputs. The uniform bytes
        /// must remain valid through Submit. The next Prepare or Record replaces pending work.
        /// @return Whether all live packets are ready for late attachment binding.
        bool Prepare(const FilterRun& run);

        /// @param surface Active picture on the recording thread.
        /// @param inputs External images in declaration order.
        /// @return Whether the prepared stream was submitted. Consumes the pending work on every attempt.
        bool Submit(host::render::FrameSurface& surface, std::span<const host::render::TargetHandle> inputs);

        /// @param surface Active picture supplying the colour format and optional destination.
        /// @param run Selected schedule and bindings.
        /// @return False if bindings, attachments or allocation prevent the requested result.
        bool Record(host::render::FrameSurface& surface, const FilterRun& run);

    private:
        /// @param surface Picture receiving the draws.
        /// @param inputs External bindings in declaration order.
        /// @param immediate Optional request replacing any prepared stream.
        /// @return Whether every live draw was submitted.
        bool Execute(host::render::FrameSurface& surface, std::span<const host::render::TargetHandle> inputs, const FilterRun* immediate);
        struct Plan;
        host::render::Renderer& recorder; ///< Device owning the pool.
        std::unique_ptr<Plan> plan;       ///< Last successful compilation.
    };
}
