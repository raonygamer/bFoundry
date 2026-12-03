#pragma once
#include <blackout/Cinematics.hpp>
#include <blackout/ServiceRef.hpp>
#include <filesystem>
#include <string>

namespace blackout
{
    struct MovieFolder
    {
        // Replaces each retail movie that has an MP4 of the same name in a folder of the mod, so assets/videos/intro.mp4
        // plays for d:/videos/intro.xmv. True when at least one was registered and none was refused.
        static bool publish(const ModAPI& api, const char* directory, const char* folder = "assets/videos", int priority = 0)
        {
            ServiceRef<Cinematics> cinematics(api, CinematicsService);
            if (!cinematics || !directory || !folder)
                return false;
            const auto videos = std::filesystem::path(reinterpret_cast<const char8_t*>(directory)) / folder;
            std::error_code error;
            bool registered = false;
            for (std::filesystem::directory_iterator movie(videos, error), end; !error && movie != end; movie.increment(error))
            {
                const auto& path = movie->path();
                if (path.extension() != ".mp4" || !movie->is_regular_file(error))
                    continue;
                const auto original = u8"d:/videos/" + path.stem().u8string() + u8".xmv";
                const auto replacement = std::u8string(reinterpret_cast<const char8_t*>(folder)) + u8"/" + path.filename().u8string();
                if (!cinematics->registerReplacement(api, reinterpret_cast<const char*>(original.c_str()), reinterpret_cast<const char*>(replacement.c_str()), priority))
                {
                    api.log(reinterpret_cast<const char*>(replacement.c_str()));
                    return false;
                }
                registered = true;
            }
            return registered && !error;
        }
    };
}
