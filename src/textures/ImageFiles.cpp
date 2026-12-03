#include "ImageFiles.hpp"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <vector>
#define NOMINMAX
#include <windows.h>

// wincodec.h uses the COM types declared by windows.h.
#include <wincodec.h>
#include <wrl/client.h>

namespace textures
{
    namespace
    {
        using Microsoft::WRL::ComPtr;

        constexpr std::uint32_t fourCC(char a, char b, char c, char d)
        {
            return std::uint32_t(std::uint8_t(a)) | std::uint32_t(std::uint8_t(b)) << 8 | std::uint32_t(std::uint8_t(c)) << 16 | std::uint32_t(std::uint8_t(d)) << 24;
        }

        struct DDSPixelFormat
        {
            std::uint32_t Size, Flags, FourCC, Bits, Red, Green, Blue, Alpha;
        };

        struct DDSHeader
        {
            std::uint32_t Magic, Size, Flags, Height, Width, Pitch, Depth, Mips, Reserved[11];
            DDSPixelFormat Pixels;
            std::uint32_t Caps, Caps2, Caps3, Caps4, Reserved2;
        };

        static_assert(sizeof(DDSHeader) == 128);

        struct DDSExtension
        {
            std::uint32_t Format, Dimension, Misc, Layers, Misc2;
        };

        constexpr std::uint32_t s_HasFourCC = 0x4, s_Texture2D = 3, s_Cube = 0x200, s_Volume = 0x200000;
        // larger than a full 8192 chain of BGRA8
        constexpr std::uintmax_t s_MaximumFile = 400u << 20;

        std::uint32_t ddsFormat(const DDSHeader& header, std::ifstream& file)
        {
            const auto& pixels = header.Pixels;
            if (!(pixels.Flags & s_HasFourCC))
            {
                if (pixels.Bits != 32 || pixels.Green != 0xff00 || pixels.Alpha != 0xff000000)
                    return 0;
                return pixels.Red == 0xff0000 ? format::BGRA8 : pixels.Red == 0xff ? format::RGBA8
                                                                                   : 0;
            }

            struct Code
            {
                std::uint32_t Value, Format;
            };

            // DXT2 and DXT4 are DXT3 and DXT5 whose colours were multiplied by alpha beforehand
            static constexpr Code s_Codes[]{
                { fourCC('D', 'X', 'T', '1'), format::BC1 },
                { fourCC('D', 'X', 'T', '2'), format::BC2 },
                { fourCC('D', 'X', 'T', '3'), format::BC2 },
                { fourCC('D', 'X', 'T', '4'), format::BC3 },
                { fourCC('D', 'X', 'T', '5'), format::BC3 },
                { fourCC('A', 'T', 'I', '1'), format::BC4 },
                { fourCC('B', 'C', '4', 'U'), format::BC4 },
                { fourCC('B', 'C', '4', 'S'), format::BC4Signed },
                { fourCC('A', 'T', 'I', '2'), format::BC5 },
                { fourCC('B', 'C', '5', 'U'), format::BC5 },
                { fourCC('B', 'C', '5', 'S'), format::BC5Signed },
            };
            for (const auto& code : s_Codes)
                if (pixels.FourCC == code.Value)
                    return code.Format;
            DDSExtension extension{};
            if (pixels.FourCC != fourCC('D', 'X', '1', '0') || !file.read(reinterpret_cast<char*>(&extension), sizeof(extension)) || extension.Dimension != s_Texture2D || extension.Layers > 1)
                return 0;
            // the console's colours are sampled as they are, so an sRGB format loads as its plain twin
            static constexpr Code s_Gamma[]{ { 29, format::RGBA8 }, { 72, format::BC1 }, { 75, format::BC2 }, { 78, format::BC3 }, { 91, format::BGRA8 }, { 99, format::BC7 } };
            for (const auto& gamma : s_Gamma)
                if (extension.Format == gamma.Value)
                    return gamma.Format;
            return format::supported(extension.Format) ? extension.Format : 0;
        }
    }

    ImageFiles::~ImageFiles()
    {
        if (m_Factory)
            m_Factory->Release();
    }

    bool ImageFiles::load(const std::filesystem::path& path, Image& image)
    {
        auto extension = path.extension().string();
        std::ranges::transform(extension, extension.begin(), [](char c)
        {
            return c >= 'A' && c <= 'Z' ? char(c + 'a' - 'A') : c;
        });
        return extension == ".dds" ? loadDDS(path, image) : loadPNG(path, image);
    }

    bool ImageFiles::loadDDS(const std::filesystem::path& path, Image& image)
    {
        std::error_code error;
        if (std::filesystem::file_size(path, error) > s_MaximumFile || error)
            return false;
        std::ifstream file(path, std::ios::binary);
        DDSHeader header{};
        if (!file.read(reinterpret_cast<char*>(&header), sizeof(header)) || header.Magic != fourCC('D', 'D', 'S', ' ') || header.Size != 124 || (header.Caps2 & (s_Cube | s_Volume)))
            return false;
        const auto value = ddsFormat(header, file);
        if (!value || !header.Width || !header.Height || header.Width > 8192 || header.Height > 8192)
            return false;
        const auto count = std::clamp(header.Mips, 1u, 14u);
        std::vector<std::vector<std::uint8_t>> data;
        std::vector<blackout::TextureLevel> levels;
        for (std::uint32_t level = 0; level < count && (std::max(header.Width, header.Height) >> level); ++level)
        {
            const auto pitch = format::pitch(value, std::max(1u, header.Width >> level));
            const auto rows = format::rows(value, std::max(1u, header.Height >> level));
            auto& bytes = data.emplace_back(std::size_t(pitch) * rows);
            if (!file.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size())))
                return false;
            levels.push_back({ nullptr, pitch, rows });
        }
        for (std::size_t i = 0; i < levels.size(); ++i) levels[i].Data = data[i].data();
        return image.assign({ value, header.Width, header.Height, std::uint32_t(levels.size()), levels.data() });
    }

    IWICImagingFactory* ImageFiles::factory()
    {
        if (!m_Factory)
            CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_Factory));
        return m_Factory;
    }

    bool ImageFiles::loadPNG(const std::filesystem::path& path, Image& image)
    {
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        UINT width{}, height{};
        if (!factory() || FAILED(m_Factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) ||
            FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height)) || !width || !height || width > 8192 || height > 8192 ||
            FAILED(m_Factory->CreateFormatConverter(&converter)) ||
            FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
            return false;
        image.reset(format::BGRA8, width, height);
        auto* pixels = image.addLevel();
        if (FAILED(converter->CopyPixels(nullptr, width * 4, width * height * 4, pixels)))
            return false;
        image.buildMips();
        return true;
    }

    bool ImageFiles::savePNG(const std::filesystem::path& path, const Image& image)
    {
        const auto view = image.view();
        if (!factory() || view.Format != format::BGRA8 || !view.LevelCount)
            return false;
        // a file appears under its name once it is whole
        auto partial = path;
        partial += L".part";
        {
            ComPtr<IWICStream> stream;
            ComPtr<IWICBitmapEncoder> encoder;
            ComPtr<IWICBitmapFrameEncode> frame;
            WICPixelFormatGUID pixels = GUID_WICPixelFormat32bppBGRA;
            const auto& level = view.Levels[0];
            if (FAILED(m_Factory->CreateStream(&stream)) || FAILED(stream->InitializeFromFilename(partial.c_str(), GENERIC_WRITE)) ||
                FAILED(m_Factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) || FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
                FAILED(encoder->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) || FAILED(frame->SetSize(view.Width, view.Height)) ||
                FAILED(frame->SetPixelFormat(&pixels)) || pixels != GUID_WICPixelFormat32bppBGRA ||
                FAILED(frame->WritePixels(view.Height, level.Pitch, level.Pitch * view.Height, const_cast<BYTE*>(level.Data))) || FAILED(frame->Commit()) || FAILED(encoder->Commit()))
                return false;
        }
        std::error_code error;
        std::filesystem::rename(partial, path, error);
        return !error;
    }
}
