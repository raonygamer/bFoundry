#include <foundry/interface/MenuRails.hpp>

#include <foundry/ui/ClipGeometry.hpp>

#include <array>
#include <cmath>

namespace foundry::interface
{
    namespace
    {
        // The selector open on a row, its arms and ticks.
        constexpr std::uint32_t OpenFrame = 9;
        constexpr std::int32_t LeftArmDepth = 3, RightArmDepth = 5;
        constexpr std::int32_t LeftTickDepth = 9, RightTickDepth = 7;
        // A panel's rail stroke: at depth 9, or inside depth 7 on the mirrored panel.
        constexpr std::int32_t RailDepth = 9, MirroredPanelDepth = 7, MirroredRailDepth = 1;
        constexpr float LeastArmWidth = 5.f;
        constexpr float LeastRailWidth = 3.f, MostRailWidth = 8.f, LeastRailHeight = 400.f;
        // Closer than this, the arm already ends on the rail.
        constexpr float Fitted = .025f;
    }

    void MenuRails::Place(const ui::animation::MenuFrame& frame)
    {
        const GPointer<apt::CIH> bar = frame.Main->Child("ButtonSelector");
        const GPointer<apt::SpriteInst> barData = bar ? bar->GetSprite() : nullptr;
        if (!barData || !bar->GetCharacter() || barData->Frame != OpenFrame)
        {
            return;
        }
        for (const bool left : { true, false })
        {
            const GPointer<apt::CIH> arm = bar->ChildAtDepth(left ? LeftArmDepth : RightArmDepth);
            const GPointer<apt::CIH> tick = bar->ChildAtDepth(left ? LeftTickDepth : RightTickDepth);
            const std::optional<apt::Bounds> line = arm && tick ? frame.Geometry.StageBounds(arm) : std::nullopt;
            if (!line || line->Right - line->Left < LeastArmWidth)
            {
                continue;
            }
            const float outer = left ? line->Left : line->Right;
            const float inner = left ? line->Right : line->Left;
            for (GPointer<apt::CIH> panel = frame.Main->GetFirstChild(); panel; panel = panel->Next)
            {
                if (panel->Value.GetType() != apt::ValueType::CharacterSpriteInst || !panel->GetName().empty())
                {
                    continue;
                }
                const GPointer<apt::CIH> mirrored = panel->ChildAtDepth(MirroredPanelDepth);
                bool placed = false;
                for (const GPointer<apt::CIH> stroke : std::array{ panel->ChildAtDepth(RailDepth), mirrored ? mirrored->ChildAtDepth(MirroredRailDepth) : nullptr })
                {
                    const std::optional<apt::Bounds> rail = stroke ? frame.Geometry.StageBounds(stroke) : std::nullopt;
                    if (!rail)
                    {
                        continue;
                    }
                    const float width = rail->Right - rail->Left;
                    if (width < LeastRailWidth || width > MostRailWidth || rail->Bottom - rail->Top < LeastRailHeight || line->Top < rail->Top || line->Bottom > rail->Bottom)
                    {
                        continue;
                    }
                    const float edge = left ? rail->Right : rail->Left;
                    // Only a junction authored at this stroke: long arms may run off the
                    // display.
                    const float gap = std::abs(edge - outer);
                    if (gap > width || gap < Fitted)
                    {
                        continue;
                    }
                    const float factor = (edge - inner) / (outer - inner);
                    const float pivot = tick->Matrix.X;
                    arm->Matrix.X = pivot + (arm->Matrix.X - pivot) * factor;
                    arm->Matrix.A *= factor;
                    placed = true;
                    break;
                }
                if (placed)
                {
                    break;
                }
            }
        }
    }
}
