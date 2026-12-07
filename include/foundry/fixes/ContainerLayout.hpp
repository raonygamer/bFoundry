#pragma once

#include <foundry/GPointer.hpp>
#include <foundry/Padding.hpp>

#include <bjit/Memory.hpp>

#include <cstdint>

// The game's resource containers, as the front end loads them whole from the disc
// (Loading.bin, FEMain.bin and the rest) into FrontEnd::Containers: per movie, its texture
// pages, already the game's Direct3D textures, its images and geometry, and the data Apt
// plays it from. black::FrontEnd::findMovie finds a movie in them by name. The layouts are
// BLACK's (USA default.xbe).
namespace foundry::fixes::layout
{
    // A container's table of a movie's resources, by a 64-bit key.
    struct ResourceTable
    {
        struct Entry
        {
            std::uint64_t Key;
            bjit::Address Resource;
            Padding<4> Unknown0C;
        };

        Padding<8> Unknown0;
        std::uint32_t Count;
        GPointer<const Entry> Entries;

        bjit::Address find(std::uint64_t key) const noexcept
        {
            for (std::uint32_t index = 0; Entries && index < Count; ++index)
            {
                if (Entries[index].Key == key)
                {
                    return Entries[index].Resource;
                }
            }
            return 0;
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
            GPointer<const bjit::Address> Pages;
            // The movie's Apt data and its constant file, which only Apt reads.
            bjit::Address AptData;
            bjit::Address Constants;
            // By the image's index.
            GPointer<const ResourceTable> Images;
            // By the base-40 code of the shape's index in decimal (geometryKey).
            GPointer<const ResourceTable> Geometries;
        };

        GPointer<const char> Name;
        GPointer<const Data> Movie;
    };

    // A container the front end has loaded, as Loading.bin.
    struct Container
    {
        static constexpr std::uint32_t Signature = 0x26307940;

        std::uint32_t Magic;
        Padding<4> Unknown4;
        std::uint32_t Count;
        GPointer<const GPointer<const ContainerEntry>> Entries;
    };
}
