#pragma once
#include <cstdint>

namespace blackout
{
    // The entries of a folder of the game disc, on either an image or an extracted disc.
    struct DiscDirectory
    {
        using Visitor = void (*)(void* context, const char* name, bool folder);
        // path is relative to the disc root with '/', empty for the root. false when there is no such folder
        bool (*Visit)(const char* path, void* context, Visitor visitor);

        bool visit(const char* path, void* context, Visitor visitor) const
        {
            return Visit(path, context, visitor);
        }
    };

    inline constexpr char DiscDirectoryService[] = "game.disc.directory.1";
}
