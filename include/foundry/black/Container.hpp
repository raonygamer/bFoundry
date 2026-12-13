#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>

/// @file
/// The game's resource containers, as the front end loads them whole from the disc (Loading.bin, FEMain.bin and
/// the rest) into FrontEnd::Containers: per movie, its texture pages, already the game's Direct3D textures, its
/// images and geometry, and the data Apt plays it from. FrontEnd::FindMovie finds a movie in them by name. The
/// layouts are BLACK's (USA default.xbe).

namespace black
{
    using foundry::Padding;

    /// A container's table of a movie's resources, by a 64-bit key.
    struct ResourceTable
    {
        /// One resource indexed within a movie.
        struct Entry
        {
            std::uint64_t Key;             ///< Image index or encoded geometry identifier.
            GPointer<const void> Resource; ///< Resource data owned by the loaded container.
            Padding<4> UnknownC;           ///< Unmapped bytes to the end of Entry.
        };

        Padding<8> Unknown0;           ///< Unmapped bytes before Count.
        std::uint32_t Count;           ///< Number of key and resource pairs.
        GPointer<const Entry> Entries; ///< Contiguous table of resources.

        /// Searches the table in storage order.
        ///
        /// @param key Image index or base-40 geometry key.
        /// @return The first matching resource, or null if absent or the table has no storage.
        GPointer<const void> Find(std::uint64_t key) const noexcept
        {
            for (std::uint32_t index = 0; Entries && index < Count; ++index)
            {
                if (Entries[index].Key == key)
                {
                    return Entries[index].Resource;
                }
            }
            return nullptr;
        }
    };

    static_assert(sizeof(ResourceTable::Entry) == 0x10);

    /// A movie in a container: its name and its data.
    struct ContainerEntry
    {
        /// The data's header: the texture pages, Apt's data, its constants and the tables.
        struct Data
        {
            Padding<4> Unknown0;     ///< Unmapped bytes before PageCount.
            std::uint32_t PageCount; ///< Number of texture headers referenced by Pages.
            /// The pages' Direct3D headers.
            GPointer<const GPointer<const void>> Pages;
            /// The movie's Apt data and its constant file, which only Apt reads.
            GPointer<const std::byte> AptData;
            GPointer<const foundry::apt::ConstantFile> Constants; ///< Apt constants associated with this movie.
            /// By the image's index.
            GPointer<const ResourceTable> Images;
            /// By the base-40 code of the shape's index in decimal (GeometryKey).
            GPointer<const ResourceTable> Geometries;
        };

        GPointer<const char> Name;  ///< Movie name compared by the front end.
        GPointer<const Data> Movie; ///< Header of the movie's data inside the loaded container.
    };

    static_assert(sizeof(ContainerEntry::Data) == 0x1C && sizeof(ContainerEntry) == 8);

    /// A container the front end has loaded, as Loading.bin.
    struct Container
    {
        static constexpr std::uint32_t Signature = 0x26307940; ///< Expected identifier for a front-end container.

        std::uint32_t Magic;                                    ///< Identifier checked against Signature before reading the table.
        Padding<4> Unknown4;                                    ///< Unmapped bytes before Count.
        std::uint32_t Count;                                    ///< Number of movie pointers in Entries.
        GPointer<const GPointer<const ContainerEntry>> Entries; ///< Table of movies borrowed from the loaded file.
    };

    static_assert(sizeof(Container) == 0x10);
}
