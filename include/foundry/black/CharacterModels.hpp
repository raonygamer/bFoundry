#pragma once

#include <foundry/black/Equipment.hpp>

#include <cstddef>
#include <cstdint>

/// @file
/// Which characters a level and its units have bodies for (USA default.xbe).

namespace black
{
    /// Attachment key and the authored socket on a soldier rig.
    /// @note The accessory loop at 0x1C59DA advances 0x30 bytes per part.
    struct CharacterAttachment
    {
        std::uint64_t Mesh;          ///< Hat, mask or shield, including its damaged variants.
        std::array<char, 32> Socket; ///< Native bone name.
        Padding<8> Unknown28;        ///< Selection flags.
    };

    /// Body definition selected by the type key at 0x1C4C77.
    struct CharacterAppearance
    {
        std::uint64_t Mesh;                             ///< Main body in the same dictionary.
        std::uint64_t Animation;                        ///< Controller profile.
        std::array<CharacterAttachment, 4> Attachments; ///< Optional parts in selection order.
        std::uint32_t Count;                            ///< Authored attachment count.
    };

    /// @note At 0x17BDC7 the title pairs a skeleton with an optional extra clip set.
    struct CharacterAnimation
    {
        std::uint64_t Skeleton; ///< Rig resource.
        std::uint64_t Clips;    ///< Optional moves beyond the shared level clips.
    };

    static_assert(sizeof(CharacterAttachment) == 0x30 && offsetof(CharacterAppearance, Count) == 0xD0);

    /// The characters' bodies in a level's StLevel.bin or a unit's StUnitNN.bin.
    ///
    /// @note As a level or a unit starts, 0x1C4C30 looks each character type up in Types and keeps its body in the
    ///       character pool, at +0x7A20. A type neither has keeps what the last unit left there, and a character made of
    ///       it reads that body without a check (0x1C5C60).
    struct CharacterModels
    {
        Padding<0x1C> Unknown0;               ///< Resource header.
        GPointer<ModelDictionary> Textures;   ///< Materials of the bodies and their accessories.
        GPointer<ModelDictionary> Models;     ///< The bodies, by name.
        GPointer<ModelDictionary> Types;      ///< How each character type looks, by its TypeKeys.
        GPointer<ModelDictionary> Animations; ///< Character animation sets matched at 0x17BDBA.
        GPointer<ModelDictionary> Clips;      ///< Per-set clips matched at 0x17BE63.
        GPointer<ModelDictionary> Common;     ///< Shared animation groups at 0x17BD17.
        GPointer<ModelDictionary> Skeletons;  ///< Per-set skeletons matched at 0x17BE45.

        /// Resolves the dictionaries and registers textures and models in the current resource manager.
        ///
        /// @note EDI points at the character block in either StLevel.bin (0xB6105) or StUnitNN.bin (0xB70C3).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<CharacterModels>>)>::Resolved Relocate;

        /// The key of each character type, by AIBrain::Type.
        ///
        /// @note 44 of them, read at 0x1C4C60.
        FOUNDRY_API static GPointer<const std::uint64_t>::Resolved TypeKeys;
        static constexpr std::uint32_t TypeCount = 44; ///< How many TypeKeys there are.

        /// @param type A character type, as AIBrain::Type.
        /// @return Whether characters of it have a body here.
        bool Has(std::uint32_t type) const noexcept
        {
            if (!Types || !TypeKeys || type >= TypeCount)
            {
                return false;
            }
            const std::uint64_t key = TypeKeys[type];
            for (std::uint32_t index = 0; index < Types->Count; ++index)
            {
                if (Types->Entries[index].ID() == key)
                {
                    return true;
                }
            }
            return false;
        }
    };

    static_assert(offsetof(CharacterModels, Textures) == 0x1C && offsetof(CharacterModels, Models) == 0x20 && offsetof(CharacterModels, Types) == 0x24);
    static_assert(offsetof(CharacterModels, Animations) == 0x28 && offsetof(CharacterModels, Skeletons) == 0x34);
}
