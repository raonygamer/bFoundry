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
    // The movies' motion between the frames of their timelines: Apt moves clips once a
    // frame of its timeline, a thirtieth of a second, however often the display draws. Each
    // draw shows the clips' matrices and colours between their last two frames, as far as
    // the time since the last has gone, one frame behind, and restores them after. A list's rows
    // are shown as their drawn place is in its window (ClipViewport). On the title's thread,
    // around Apt's drawing.
    class FOUNDRY_API MovieInterpolation
    {
    public:
        // What a draw shows.
        struct Draw
        {
            // The movie to move, and the first of the levels' movies to move all of them
            // instead, or null.
            GPointer<apt::CIH> Root, FirstMovie;
            // Apt's clock, in milliseconds; the length of a frame; the time since the last.
            std::uint32_t Tick = 0, Interval = 0, Remainder = 0;
        };

        // Before the draw: moves the clips.
        void begin(const Draw& draw);
        // After it: puts them back.
        void end();

    private:
        // A clip's matrix, then its colour transform.
        using Transform = std::array<float, 14>;

        struct Sample
        {
            std::uint32_t Offset;
            Transform Values;
        };

        struct FOUNDRY_API ClipPose
        {
            bjit::guest::Address Data, Parent;
            std::uint32_t Depth, Frame;
            Transform Values;
            std::array<float, 2> Travel = {};
            // What changed it between frames, as the input and the layout do.
            std::vector<Sample> Changes;
            std::uint32_t LastDraw = 0;

            const Transform& latest() const noexcept;
            void record(std::uint32_t offset, const Transform& values);
            bool samePlacement(const ClipPose& other) const noexcept;
        };

        struct Change
        {
            GPointer<apt::CIH> Clip;
            Transform Values;
        };

        struct Visibility
        {
            GPointer<apt::CIH> Clip;
            bool Shown;
        };

        static Transform read(GPointer<const apt::CIH> clip) noexcept;
        static void write(GPointer<apt::CIH> clip, const Transform& values) noexcept;
        void visit(const Draw& draw, GPointer<apt::CIH> clip, bool capture, std::uint32_t elapsed, bool parentWrapped);

        bjit::guest::Address m_Root = 0;
        std::uint32_t m_Tick = 0, m_Span = 0, m_DrawIndex = 0;
        std::unordered_map<bjit::guest::Address, ClipPose> m_Previous, m_Current;
        std::vector<Change> m_Changes;
        std::vector<Visibility> m_Visibility;
    };
}
