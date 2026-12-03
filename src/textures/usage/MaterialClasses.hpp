#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace textures
{
    // A material is its class, three more bytes and the texture slots of that class, each four bytes from offset 4. A
    // model's slot holds a 1-based index into its texture names; a zone's holds the texture relative to the material.
    struct MaterialSlot
    {
        std::uint32_t Offset, Roles; // blackout::TextureRole
    };

    struct MaterialClass
    {
        std::span<const MaterialSlot> Slots;
        std::string_view Reflection; // a texture the class binds by name, empty without one
    };

    // empty for a class that binds no texture, or one whose slots are not known
    MaterialClass materialClass(std::uint8_t index);
}
