#pragma once
#include <array>
#include <blackout/FlashClip.hpp>
#include <blackout/MenuFrame.hpp>
#include <optional>
#include <vector>

namespace ui
{
    class SelectorLayout
    {
    public:
        static void place(const blackout::MenuFrame& frame, float inset);
        static float rightEdge(blackout::movie::ClipHandle selector);
        static void measure(blackout::movie::ClipHandle selector, float& left, float& right);

    private:
        using Clip = blackout::movie::ClipHandle;
        using Pose = std::array<blackout::ClipTransform, 6>;
        void bind(Clip selector, Clip anchor);
        void fit(const blackout::MenuFrame& frame, float inset);
        static SelectorLayout s_Instance;
        Clip m_Selector;
        blackout::GPointer<blackout::movie::SpriteCharacter> m_Character;
        std::vector<Pose> m_Poses;
        std::array<blackout::ClipBounds, 2> m_ArmBounds{};
        std::optional<float> m_RowOrigin;
        float m_Left{}, m_Right{};
        bool m_Fitted{};
    };
}
