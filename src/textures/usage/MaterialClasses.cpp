#include "MaterialClasses.hpp"
#include <blackout/Textures.hpp>

namespace textures
{
    namespace
    {
        using Role = blackout::TextureRole;

        // from each class's bind and fix-up routines, in the table the renderer fills at 0x157DB0
        constexpr MaterialSlot s_Plain[]{ { 4, Role::Colour } };
        // 0x1714F0: the lightmap on stage 1 over the colour on stage 0
        constexpr MaterialSlot s_Lit[]{ { 4, Role::Lightmap }, { 8, Role::Colour } };
        // 0x171350: lit, with a reflection on stage 2 that the colour's alpha gates
        constexpr MaterialSlot s_LitReflective[]{ { 4, Role::Lightmap }, { 8, Role::Colour | Role::ReflectionMask }, { 12, Role::Reflection } };
        // 0x171550 and 0x1716F0: the weapons' shine
        constexpr MaterialSlot s_Shiny[]{ { 4, Role::Colour | Role::ReflectionMask } };
        constexpr std::string_view s_GunReflection = "GunReflectMap";
    }

    MaterialClass materialClass(std::uint8_t index)
    {
        switch (index)
        {
        case 0:
        case 2:
        case 5:
        case 12:
        case 15:
            return { s_Plain, {} };
        case 1:
            return { s_Lit, {} };
        case 4:
        case 7:
            return { s_Shiny, s_GunReflection };
        case 8:
            return { s_LitReflective, {} };
        default:
            return {};
        }
    }
}
