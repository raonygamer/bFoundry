#pragma once

#include <foundry/Export.hpp>

#include <foundry/text/FontFace.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>

#include <filesystem>
#include <memory>

namespace foundry::text
{
    /// The TrueType faces rebuilt from the game's bitmap fonts, kept as Big.ttf and Small.ttf in a folder and
    /// used again while the bitmap, its metrics and the reconstruction's revision are the same.
    class FOUNDRY_API FontCache
    {
    public:
        /// Reuses a validated face or rebuilds it, saving a successful reconstruction when caching is enabled.
        ///
        /// @param folder Cache directory, empty to skip disk access.
        /// @param source Decoded bitmap and metrics.
        /// @param big True for Big.ttf, false for Small.ttf.
        /// @param bigSource Optional large face providing ©, ® and ™ during small face reconstruction.
        /// @return Owned face or null if reconstruction or loading fails.
        static std::unique_ptr<FontFace> Load(const std::filesystem::path& folder, const BitmapFace& source, bool big, const BitmapFace* bigSource = nullptr);
    };
}
