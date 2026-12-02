#pragma once
#include <blackout/ModAPI.hpp>

namespace blackout
{
    inline constexpr char CinematicsService[] = "cinematics.replacements.1";

    struct Cinematics
    {
        Handle (*RegisterReplacement)(const ModAPI&, const char*, const char*, int);

        // Paths identify a retail XMV and a file under the caller's assets/ directory.
        // Higher priority wins. Equal priorities are ordered by ascending module ID.
        Handle registerReplacement(const ModAPI& owner, const char* movie, const char* asset, int priority = 0) const
        {
            return RegisterReplacement(owner, movie, asset, priority);
        }
    };
}
