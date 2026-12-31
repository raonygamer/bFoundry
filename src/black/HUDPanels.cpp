#include <foundry/black/HUDPanels.hpp>

namespace black
{
    void PlayerHUD::SetPanelsShown(bool shown) noexcept
    {
        if (!List.Layers)
            return;
        const auto mark = [&](const auto& part)
        {
            for (std::uint16_t i = 0; i < part.LayerCount; ++i)
            {
                std::uint32_t& flags = List.Layers[part.Component.Layer + i].Flags;
                flags = shown ? flags & ~HUDLayer::Skipped : flags | HUDLayer::Skipped;
            }
        };
        if (Health)
        {
            mark(*Health);
            mark(Health->Strokes);
            mark(Health->Medkits);
        }
        if (Weapon)
        {
            mark(*Weapon);
            mark(Weapon->Label);
            mark(Weapon->Counters);
        }
    }

    bool PlayerHUD::ShowsPanels() const noexcept
    {
        return Weapon && Weapon->Component.Bounds && Weapon->Component.Bounds->Colour[3] > 0.f;
    }
}
