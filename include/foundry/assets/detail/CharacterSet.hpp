#pragma once

#include <foundry/assets/ModelArchive.hpp>
#include <foundry/assets/Source.hpp>
#include <foundry/black/CharacterModels.hpp>

#include <map>
#include <vector>

namespace foundry::script
{
    struct Preparing;
}

namespace foundry::assets
{
    /// Original CPU records. Clip sets contain self-relative fixup lists which
    /// BLACK consumes in place, so each destination must receive a fresh copy.
    struct FOUNDRY_API CharacterData
    {
        /// Native keys and owned, unrelocated records.
        using Records = std::map<std::uint64_t, std::vector<std::byte>>;

        Records Types;      ///< Body and accessory descriptors.
        Records Animations; ///< Skeleton and optional clip keys.
        Records Clips;      ///< Per-profile actions.
        Records Skeletons;  ///< Named rig data.

        /// @param data Original character section, before BLACK relocates it.
        /// @return Whether every dictionary and typed record is available.
        bool Read(std::span<const std::byte> data);
    };

    /// One source cast, retaining only immutable CPU data and GPU-resident models.
    struct FOUNDRY_API CharacterSet
    {
        CharacterData Data;  ///< CPU-side definitions.
        ModelArchive Models; ///< Materials bound in the original texture namespace.

        /// @param source Mounted stage or unit coordinates.
        /// @return Whether the requested set is complete.
        bool Load(Source source);
    };

    /// Imports a batch into the stage file while it is still private to the loader.
    ///
    /// @param library Casts already validated during this run, populated on demand.
    /// @param event Synchronous destination stage event.
    /// @param source Source of missing character types.
    /// @param types Indices into CharacterModels::TypeKeys.
    /// @return Whether all requested characters have complete models and animation sets.
    FOUNDRY_API bool ImportCharacters(std::map<Source, CharacterSet>& library, script::Preparing& event, Source source, std::span<const std::uint32_t> types);
}
