#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>

// The game's resource containers, as the front end loads them whole from the disc
// (Loading.bin, FEMain.bin and the rest) into FrontEnd::Containers: per movie, its texture
// pages, already the game's Direct3D textures, its images and geometry, and the data Apt
// plays it from. FrontEnd::findMovie finds a movie in them by name. The layouts are BLACK's
// (USA default.xbe).
namespace black
{
    using foundry::Padding;

    // A container's table of a movie's resources, by a 64-bit key.
    struct ResourceTable
    {
        struct Entry
        {
            std::uint64_t Key;
            GPointer<const void> Resource;
            Padding<4> UnknownC;
        };

        Padding<8> Unknown0;
        std::uint32_t Count;
        GPointer<const Entry> Entries;

        GPointer<const void> find(std::uint64_t key) const noexcept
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

    // A movie in a container: its name and its data.
    struct ContainerEntry
    {
        // The data's header: the texture pages, Apt's data, its constants and the tables.
        struct Data
        {
            Padding<4> Unknown0;
            std::uint32_t PageCount;
            // The pages' Direct3D headers.
            GPointer<const GPointer<const void>> Pages;
            // The movie's Apt data and its constant file, which only Apt reads.
            GPointer<const std::byte> AptData;
            GPointer<const foundry::apt::ConstantFile> Constants;
            // By the image's index.
            GPointer<const ResourceTable> Images;
            // By the base-40 code of the shape's index in decimal (geometryKey).
            GPointer<const ResourceTable> Geometries;
        };

        GPointer<const char> Name;
        GPointer<const Data> Movie;
    };

    static_assert(sizeof(ContainerEntry::Data) == 0x1C && sizeof(ContainerEntry) == 8);

    // A container the front end has loaded, as Loading.bin.
    struct Container
    {
        static constexpr std::uint32_t Signature = 0x26307940;

        std::uint32_t Magic;
        Padding<4> Unknown4;
        std::uint32_t Count;
        GPointer<const GPointer<const ContainerEntry>> Entries;
    };

    static_assert(sizeof(Container) == 0x10);
}
