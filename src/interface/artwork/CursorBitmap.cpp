#include "CursorBitmap.hpp"
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <algorithm>
#include <cmath>
#include <utility>
#include <wincodec.h>
#include <windows.h>
#include <wrl/client.h>

namespace presentation
{
    namespace
    {
        using Microsoft::WRL::ComPtr;

        class Imaging
        {
        public:
            Imaging()
            {
                if (SUCCEEDED(m_Initialized) || m_Initialized == RPC_E_CHANGED_MODE)
                    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Factory));
            }

            ~Imaging()
            {
                Factory.Reset();
                if (SUCCEEDED(m_Initialized))
                    CoUninitialize();
            }

            ComPtr<IWICImagingFactory> Factory;

        private:
            HRESULT m_Initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        };

        constexpr UINT s_PixelBytes = sizeof(std::uint32_t);
        // WIC takes a 32-bit buffer length. Bound the decoded cursor working set as well.
        constexpr std::uint64_t s_MaxPixels = 16 * 1024 * 1024;

        bool fits(UINT width, UINT height)
        {
            return width && height && std::uint64_t(width) * height <= s_MaxPixels;
        }

        UINT extent(const std::vector<std::uint32_t>& pixels, UINT width, UINT height)
        {
            UINT left = width, top = height, right{}, bottom{};
            for (UINT y = 0; y < height; ++y)
                for (UINT x = 0; x < width; ++x)
                    if ((pixels[std::size_t(y) * width + x] >> 24) >= 32)
                    {
                        left = std::min(left, x);
                        top = std::min(top, y);
                        right = std::max(right, x + 1);
                        bottom = std::max(bottom, y + 1);
                    }
            return right > left ? std::max(right - left, bottom - top) : std::max(width, height);
        }

        HCURSOR createHandle(IWICBitmapSource& image, UINT width, UINT height)
        {
            BITMAPV5HEADER header{};
            header.bV5Size = sizeof(header);
            header.bV5Width = LONG(width);
            header.bV5Height = -LONG(height);
            header.bV5Planes = 1;
            header.bV5BitCount = 32;
            header.bV5Compression = BI_BITFIELDS;
            header.bV5RedMask = 0x00FF0000;
            header.bV5GreenMask = 0x0000FF00;
            header.bV5BlueMask = 0x000000FF;
            header.bV5AlphaMask = 0xFF000000;
            void* bits{};
            HBITMAP color = CreateDIBSection(nullptr, reinterpret_cast<BITMAPINFO*>(&header), DIB_RGB_COLORS, &bits, nullptr, 0);
            HCURSOR cursor{};
            if (bits && SUCCEEDED(image.CopyPixels(nullptr, width * s_PixelBytes, width * height * s_PixelBytes, static_cast<BYTE*>(bits))))
            {
                if (const auto mask = CreateBitmap(int(width), int(height), 1, 1, nullptr))
                {
                    ICONINFO info{ FALSE, 0, 0, mask, color };
                    cursor = CreateIconIndirect(&info);
                    DeleteObject(mask);
                }
            }
            if (color)
                DeleteObject(color);
            return cursor;
        }
    }

    bool CursorBitmap::load(const std::filesystem::path& path)
    {
        Imaging imaging;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        UINT width{}, height{};
        if (!imaging.Factory || FAILED(imaging.Factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder)) ||
            FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height)) || !fits(width, height) ||
            FAILED(imaging.Factory->CreateFormatConverter(&converter)) ||
            FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
            return false;
        std::vector<std::uint32_t> pixels(std::size_t(width) * height);
        if (FAILED(converter->CopyPixels(nullptr, width * s_PixelBytes, width * height * s_PixelBytes, reinterpret_cast<BYTE*>(pixels.data()))))
            return false;
        m_VisibleExtent = extent(pixels, width, height);
        m_Width = width;
        m_Height = height;
        m_Pixels = std::move(pixels);
        return true;
    }

    void* CursorBitmap::createCursor(std::uint32_t frameHeight)
    {
        if (!frameHeight || !m_VisibleExtent)
            return nullptr;
        const double scale = double(frameHeight) * 17. / (480. * m_VisibleExtent);
        const double scaledWidth = std::max(1., std::round(m_Width * scale));
        const double scaledHeight = std::max(1., std::round(m_Height * scale));
        if (scaledWidth * scaledHeight > s_MaxPixels)
            return nullptr;
        const UINT width = UINT(scaledWidth), height = UINT(scaledHeight);
        Imaging imaging;
        ComPtr<IWICBitmap> original;
        ComPtr<IWICBitmapScaler> scaler;
        ComPtr<IWICFormatConverter> straight;
        // CreateBitmapFromMemory copies the source. Filtering premultiplied pixels
        // keeps transparent edge colors out of the resized Windows cursor.
        if (!imaging.Factory || FAILED(imaging.Factory->CreateBitmapFromMemory(m_Width, m_Height, GUID_WICPixelFormat32bppPBGRA, m_Width * s_PixelBytes, m_Width * m_Height * s_PixelBytes, reinterpret_cast<BYTE*>(m_Pixels.data()), &original)) ||
            FAILED(imaging.Factory->CreateBitmapScaler(&scaler)) || FAILED(scaler->Initialize(original.Get(), width, height, WICBitmapInterpolationModeHighQualityCubic)) ||
            FAILED(imaging.Factory->CreateFormatConverter(&straight)) || FAILED(straight->Initialize(scaler.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
            return nullptr;
        return createHandle(*straight.Get(), width, height);
    }
}
