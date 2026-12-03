#pragma once
#include "Image.hpp"
#include <filesystem>

struct IWICImagingFactory;

namespace textures
{
    // DDS and PNG files. Used from one thread, which has initialized COM.
    class ImageFiles
    {
    public:
        ImageFiles() = default;
        ImageFiles(const ImageFiles&) = delete;
        ImageFiles& operator=(const ImageFiles&) = delete;
        ~ImageFiles();

        // a PNG gets a full set of mips; a DDS keeps the levels it has
        bool load(const std::filesystem::path& path, Image& image);
        // level 0 of a BGRA8 image
        bool savePNG(const std::filesystem::path& path, const Image& image);

    private:
        static bool loadDDS(const std::filesystem::path& path, Image& image);
        bool loadPNG(const std::filesystem::path& path, Image& image);
        IWICImagingFactory* factory();

        IWICImagingFactory* m_Factory{};
    };
}
