#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>

#include <foundry/GPointer.hpp>

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace foundry::ui::animation
{
    /// Draws Apt motion one timeline frame behind and restores the original clips afterwards.
    ///
    /// Each draw interpolates the last two frames' matrices and colours. A list row's visibility follows its
    /// drawn position in ClipViewport.
    ///
    /// @note Pair Begin and End around Apt drawing on the title's thread. BLACK advances movie timelines at
    ///       roughly 30 Hz even when drawing more frequently.
    class FOUNDRY_API MovieInterpolation
    {
    public:
        /// Borrowed movie roots and the Apt clock for one draw.
        struct Draw
        {
            GPointer<apt::CIH> Root, ///< Movie defining continuity.
                FirstMovie;          ///< Optional head of the level list to visit instead of Root.
            std::uint32_t Tick = 0,  ///< Apt clock in milliseconds.
                Interval = 0,        ///< Milliseconds per timeline frame.
                Remainder = 0;       ///< Milliseconds since the latest frame.
        };

        /// Samples the movie and applies temporary poses and visibility.
        ///
        /// @note Keep the visited clips alive until End. A changed root or zero interval discards history.
        /// @param draw Clock and movies for this draw. A missing root or zero interval skips interpolation.
        void Begin(const Draw& draw);
        /// Restores every changed matrix, colour and visibility flag from this draw.
        void End();

    private:
        /// A clip's matrix, then its colour transform.
        using Transform = std::array<float, 14>;

        /// Change to a clip between two Apt ticks.
        struct Sample
        {
            std::uint32_t Offset; ///< Milliseconds from the start of the sampled frame.
            Transform Values;     ///< Matrix and colour channels at this offset.
        };

        /// Samples for one uninterrupted placement of a clip.
        struct FOUNDRY_API ClipPose
        {
            bjit::guest::Address Data, ///< Instance address for identifying replacement.
                Parent;                ///< Parent address for detecting reparenting.
            std::uint32_t Depth,       ///< Display depth at capture.
                Frame;                 ///< Timeline frame for detecting loops.
            Transform Values;          ///< Pose at the tick with horizontal content alignment removed.
            /// Previous translation step used to continue tiled motion across a loop.
            std::array<float, 2> Travel = {};
            /// What changed it between frames, as the input and the layout do.
            std::vector<Sample> Changes;
            std::uint32_t LastDraw = 0; ///< Last draw sequence number in which the clip participated.

            /// Finds the last recorded state.
            ///
            /// @return Borrowed last change or initial values, valid until the next edit.
            const Transform& GetLatest() const noexcept;
            /// Stores a distinct pose, replacing an earlier sample at the same offset.
            ///
            /// @param offset Nondecreasing milliseconds from the tick, zero for the initial pose.
            /// @param values Matrix and colour channels after layout or input.
            void Record(std::uint32_t offset, const Transform& values);
            /// Checks whether interpolation can continue across a tick.
            ///
            /// @param other Pose from another sample of this clip.
            /// @return True for the same instance, parent and depth.
            bool SamePlacement(const ClipPose& other) const noexcept;
        };

        /// Original pose saved before writing an interpolated one.
        struct Change
        {
            GPointer<apt::CIH> Clip; ///< Live clip to restore after drawing.
            Transform Values;        ///< Channels including the current horizontal alignment.
        };

        /// Original visibility of a row crossing its viewport edge.
        struct Visibility
        {
            GPointer<apt::CIH> Clip; ///< Live row whose visibility was changed.
            bool Shown;              ///< Whether Apt showed the row before interpolation.
        };

        /// Captures a clip's channels.
        ///
        /// @param clip Live clip to sample.
        /// @return Six matrix values followed by eight colour coefficients.
        static Transform Read(GPointer<const apt::CIH> clip) noexcept;
        /// Replaces both transforms without advancing the clip.
        ///
        /// @param clip Live clip to change.
        /// @param values Channels in the order returned by Read.
        static void Write(GPointer<apt::CIH> clip, const Transform& values) noexcept;
        /// Samples and interpolates a subtree, discarding stale history after a gap or placement change.
        ///
        /// @param draw Clock and movie selection.
        /// @param clip Live root of the subtree.
        /// @param capture Whether a new Apt tick starts a sample set.
        /// @param elapsed Milliseconds into the sampled span to display.
        /// @param parentWrapped Whether the parent's timeline just looped, allowing tiled strips to continue
        ///        across the seam.
        void Visit(const Draw& draw, GPointer<apt::CIH> clip, bool capture, std::uint32_t elapsed, bool parentWrapped);

        bjit::guest::Address root = 0;                               ///< Address identifying the current movie history.
        std::uint32_t tick = 0,                                      ///< Last Apt tick in milliseconds.
            span = 0,                                                ///< Sampled duration in milliseconds.
            drawIndex = 0;                                           ///< Consecutive draw counter.
        std::unordered_map<bjit::guest::Address, ClipPose> previous, ///< Prior poses by clip address.
            current;                                                 ///< Current poses by clip address.
        std::vector<Change> changes;                                 ///< Poses awaiting restoration by End.
        std::vector<Visibility> visibility;                          ///< Visibility overrides awaiting restoration by End.
    };
}
