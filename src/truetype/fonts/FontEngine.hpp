#pragma once
#include <blackout/Fonts.hpp>
#include <dwrite_3.h>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <wrl/client.h>

namespace fonts
{
    using Microsoft::WRL::ComPtr;

    class FontFace
    {
    public:
        ~FontFace();
        bool glyph(std::uint32_t unicode, float size, blackout::GlyphMetrics& result) const;
        blackout::FaceMetrics metrics() const;
        ComPtr<IDWriteFontFace3> Face;
        ComPtr<IDWriteFontCollection1> Collection;
        std::wstring Family;

    private:
        friend class FontEngine;
        ComPtr<IDWriteFactory5> m_Factory;
        ComPtr<IDWriteInMemoryFontFileLoader> m_Loader;
    };

    class FontEngine
    {
    public:
        bool initialize();
        std::shared_ptr<FontFace> fromMemory(const void* bytes, std::size_t size, std::uint32_t index) const;
        std::shared_ptr<FontFace> fromFile(const std::filesystem::path& file, std::uint32_t index) const;

        IDWriteFactory5* factory() const
        {
            return m_Factory.Get();
        }

    private:
        bool readFace(FontFace& face, IDWriteFontFile* file, std::uint32_t index) const;
        ComPtr<IDWriteFactory5> m_Factory;
    };
}
