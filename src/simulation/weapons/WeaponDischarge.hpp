#pragma once
#include <blackout/RetailWeaponInstance.hpp>

namespace simulation
{
    class WeaponDischarge
    {
    public:
        explicit WeaponDischarge(const retail::WeaponInstance& weapon);
        bool occurred(const retail::WeaponInstance& weapon) const;

    private:
        blackout::GPointer<retail::PrimaryFireMode> m_Primary;
        blackout::GPointer<retail::SecondaryFireMode> m_Secondary;
        std::uint16_t m_Rounds{};
        std::uint32_t m_Reserve{};
    };
}
