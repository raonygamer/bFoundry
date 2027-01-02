#pragma once

#include <foundry/black/Camera.hpp>

namespace black
{
    struct PickupTexture;

    /// Item in the game's model dictionary. Entries are relative to the dictionary on disc.
    struct ModelEntry
    {
        std::array<std::uint32_t, 2> Key; ///< Low and high halves of the name hash.
        GPointer<void> Object;            ///< Model or texture object after relocation.
        std::uint32_t Flags;              ///< Resource flags.

        /// @return Full model key.
        std::uint64_t ID() const noexcept
        {
            return (static_cast<std::uint64_t>(Key[1]) << 32) | Key[0];
        }
    };

    /// @note The loop at 0xB5F3C uses 16-byte entries.
    struct ModelDictionary
    {
        Padding<8> Unknown0;          ///< Dictionary metadata.
        std::uint32_t Count;          ///< Number of records.
        GPointer<ModelEntry> Entries; ///< First record.

        /// Rebases the entries and processes each mesh, collision tree and material.
        /// @note 0x14B50 receives ESI from the character and weapon package loaders.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<ModelDictionary>>)>::Resolved RelocateModels;
    };

    /// Stage model package loaded from guns.bin.
    struct ModelBundle
    {
        GPointer<ModelDictionary> Textures; ///< Texture dictionary.
        GPointer<ModelDictionary> Geometry; ///< Object dictionary.
        /// Turns offsets into pointers and resolves the materials in title memory.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<ModelBundle>>)>::Resolved Relocate;
    };

    /// @note 0xB5F72 searches eleven slots before inserting the loaded dictionary.
    struct Dictionaries
    {
        std::array<GPointer<ModelDictionary>, 11> Textures; ///< Active texture dictionaries.
        std::array<GPointer<ModelDictionary>, 11> Geometry; ///< Active geometry dictionaries.
    };

    /// @note Both streaming calls at 0x1F7F28 and 0x1FBA13 use the filename at +0x10.
    struct StreamJob
    {
        Padding<0x10> Unknown0;     ///< Open handle and request metadata.
        std::array<char, 256> Path; ///< Null-terminated disc path.
        Padding<8> Unknown110;      ///< Completion callback and context.
        GPointer<std::byte> Buffer; ///< First byte of the streamed file at 0x1FBAB3.
        std::uint32_t BytesRead;    ///< Total after the read at 0x1FBADB.
        Padding<0x1C> Unknown120;   ///< Transfer and completion state.
    };

    /// Disc streams and dictionary slots on the title resource manager.
    struct Resources
    {
        std::array<StreamJob, 10> Jobs;                     ///< Current streaming requests.
        Padding<0xC64 - 10 * sizeof(StreamJob)> UnknownC58; ///< Stream handles.
        Dictionaries Models;                                ///< Active stage dictionaries.

        /// Clears dictionary and cache entries belonging to the arena before its reset at 0x1FBA2E.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Resources>>, std::uint32_t)>::Resolved ForgetArena;

        /// @return Resource manager shared with the string table at USA 0x1700D0.
        static GPointer<Resources> Get() noexcept
        {
            return StringTable::Current ? GPointer<Resources>(*StringTable::Current) : nullptr;
        }

        /// Looks up the entire texture name in the current arena and level.
        /// @note 0x1FBCE0 takes the resource manager and the string, ret 8 at 0x1FBD72.
        FOUNDRY_API static GFunction<GPointer<const PickupTexture>(GPointer<Resources>, GPointer<const char>)>::Resolved FindTexture;

        /// Finds a model in the active dictionaries.
        ///
        /// @note (resources, key low and high): ret 0xC, or null when no dictionary has it. The held and dropped
        ///       weapons' models are found with it (0x1C5D0A, 0x1E0F4A).
        FOUNDRY_API static GFunction<GPointer<void>(GPointer<Resources>, std::uint32_t, std::uint32_t)>::Resolved FindModel;
    };

    static_assert(sizeof(ModelEntry) == 16 && sizeof(ModelDictionary) == 16 && sizeof(ModelBundle) == 8);
    static_assert(offsetof(StreamJob, Buffer) == 0x118 && offsetof(StreamJob, BytesRead) == 0x11C);
    static_assert(sizeof(StreamJob) == 0x13C && offsetof(Resources, Models) == 0xC64 && offsetof(Dictionaries, Geometry) == 0x2C);
}
