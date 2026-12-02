#pragma once
#include <array>
#include <blackout/ClipMotion.hpp>
#include <blackout/FlashClip.hpp>
#include <unordered_map>
#include <vector>

namespace ui
{
    class MovieInterpolation
    {
    public:
        static bool publish(const blackout::ModAPI& api);

        static MovieInterpolation& instance();
        void begin(const blackout::MenuDraw& draw, bool enabled);
        void end();

    private:
        using Transform = std::array<float, 14>;
        using ClipHandle = blackout::movie::ClipHandle;

        struct Sample
        {
            std::uint32_t Offset;
            Transform Values;
        };

        struct ClipPose
        {
            std::uint32_t Data, Parent, Depth, Frame;
            Transform Values;
            std::array<float, 2> Travel{};
            std::vector<Sample> Changes;
            const Transform& latest() const;
            void record(std::uint32_t offset, const Transform& values);
            std::uint32_t LastDraw{};
            bool samePlacement(const ClipPose& other) const;
        };

        struct DrawChange
        {
            ClipHandle Clip;
            Transform Values;
        };

        static Transform read(ClipHandle clip);
        static void write(ClipHandle clip, const Transform& values);
        void visit(const blackout::MenuDraw& draw, ClipHandle clip, bool capture, std::uint32_t elapsed, bool parentWrapped);
        std::uint32_t m_Root{}, m_Tick{}, m_Span{}, m_DrawIndex{};
        std::unordered_map<std::uint32_t, ClipPose> m_Previous, m_Current;
        std::vector<DrawChange> m_Changes;

        struct VisibilityChange
        {
            ClipHandle Clip;
            bool Shown;
        };

        std::vector<VisibilityChange> m_VisibilityChanges;
    };
}
