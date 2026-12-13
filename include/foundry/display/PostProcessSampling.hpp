#pragma once

#include <foundry/Export.hpp>

#include <runner/nv2a/TargetResampling.hpp>

namespace runner
{
    class Presentation;
}

namespace foundry::display
{
    /// Keeps the width and brightness of the game's glow and blur chain above console resolution: has bRunner
    /// average a box of taps where a pass shrinks an upscaled target, or blurs between targets smaller than the
    /// scene, for as long as it lives.
    class FOUNDRY_API PostProcessSampling
    {
    public:
        /// Installs the target sampling selector.
        ///
        /// @param presenter Presentation service kept alive through destruction.
        explicit PostProcessSampling(runner::Presentation& presenter) noexcept;
        /// Removes the sampling selector.
        ~PostProcessSampling();
        /// Reserves ownership of the selector for one installation.
        PostProcessSampling(const PostProcessSampling&) = delete;
        /// Reserves ownership of the selector for one installation.
        PostProcessSampling& operator=(const PostProcessSampling&) = delete;

        /// Chooses a box filter for downsampling or blur above console resolution.
        ///
        /// @note BLACK's blur taps between targets smaller than the scene are 7/6 texel apart. The glow chain
        ///       needs a three-texel footprint.
        /// @param read Source, destination and scene dimensions with active scale.
        /// @param kernel Filter to fill when this pass requires resampling.
        /// @return False with @p kernel untouched for other reads or scales at most 1.01.
        static bool Select(const runner::nv2a::TargetRead& read, runner::nv2a::ResampleKernel& kernel) noexcept;

    private:
        runner::Presentation& presentation; ///< Service holding the selector for this object's lifetime.
    };
}
