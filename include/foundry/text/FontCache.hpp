#pragma once

#include <foundry/Export.hpp>

#include <foundry/text/FontFace.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>

#include <filesystem>
#include <memory>

namespace foundry::text
{
    // The TrueType faces rebuilt from the game's bitmap fonts, kept as Big.ttf and
    // Small.ttf in a folder and used again while the bitmap, its metrics and the
    // reconstruction's revision are the same.
    class FOUNDRY_API FontCache
    {
    public:
        // The face of source, from the folder where it holds a valid one, otherwise rebuilt
        // and stored there; none where it cannot be built. An empty folder keeps nothing.
        // The small face takes its ©, ® and ™ from bigSource, where given.
        static std::unique_ptr<FontFace> load(const std::filesystem::path& folder, const BitmapFace& source, bool big, const BitmapFace* bigSource = nullptr);
    };
}
