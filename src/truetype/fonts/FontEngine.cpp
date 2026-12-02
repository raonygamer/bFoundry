#include "FontEngine.hpp"
#include <cmath>
#include <limits>

namespace fonts
{
    bool FontEngine::initialize()
    {
        return SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(IDWriteFactory5), reinterpret_cast<IUnknown**>(m_Factory.ReleaseAndGetAddressOf())));
    }

    FontFace::~FontFace()
    {
        Collection.Reset();
        Face.Reset();
        if (m_Loader)
            m_Factory->UnregisterFontFileLoader(m_Loader.Get());
    }

    bool FontEngine::readFace(FontFace& face, IDWriteFontFile* file, std::uint32_t index) const
    {
        BOOL supported{};
        DWRITE_FONT_FILE_TYPE type{};
        DWRITE_FONT_FACE_TYPE faceType{};
        UINT32 count{};
        if (FAILED(file->Analyze(&supported, &type, &faceType, &count)) || !supported || index >= count)
            return false;
        ComPtr<IDWriteFontFaceReference> reference;
        ComPtr<IDWriteFontSetBuilder1> builder;
        ComPtr<IDWriteFontSet> set;
        ComPtr<IDWriteLocalizedStrings> names;
        if (FAILED(m_Factory->CreateFontFaceReference(file, index, DWRITE_FONT_SIMULATIONS_NONE, &reference)) ||
            FAILED(reference->CreateFontFace(&face.Face)) ||
            FAILED(m_Factory->CreateFontSetBuilder(&builder)) || FAILED(builder->AddFontFaceReference(reference.Get())) ||
            FAILED(builder->CreateFontSet(&set)) || FAILED(m_Factory->CreateFontCollectionFromFontSet(set.Get(), &face.Collection)) ||
            FAILED(face.Face->GetFamilyNames(&names)) || !names->GetCount())
            return false;
        UINT32 length{};
        if (FAILED(names->GetStringLength(0, &length)) || !length || length > 4096)
            return false;
        std::wstring family(length + 1, L'\0');
        if (FAILED(names->GetString(0, family.data(), length + 1)))
            return false;
        family.resize(length);
        face.Family = std::move(family);
        return true;
    }

    std::shared_ptr<FontFace> FontEngine::fromFile(const std::filesystem::path& path, std::uint32_t index) const
    {
        ComPtr<IDWriteFontFile> file;
        auto face = std::make_shared<FontFace>();
        if (!m_Factory || FAILED(m_Factory->CreateFontFileReference(path.c_str(), nullptr, &file)) || !readFace(*face, file.Get(), index))
            return {};
        return face;
    }

    std::shared_ptr<FontFace> FontEngine::fromMemory(const void* bytes, std::size_t size, std::uint32_t index) const
    {
        if (!m_Factory || !bytes || !size || size > std::numeric_limits<UINT32>::max())
            return {};
        auto face = std::make_shared<FontFace>();
        ComPtr<IDWriteInMemoryFontFileLoader> loader;
        if (FAILED(m_Factory->CreateInMemoryFontFileLoader(&loader)) || FAILED(m_Factory->RegisterFontFileLoader(loader.Get())))
            return {};
        face->m_Factory = m_Factory;
        face->m_Loader = std::move(loader);
        ComPtr<IDWriteFontFile> file;
        if (FAILED(face->m_Loader->CreateInMemoryFontFileReference(m_Factory.Get(), bytes, static_cast<UINT32>(size), nullptr, &file)) || !readFace(*face, file.Get(), index))
            return {};
        return face;
    }

    blackout::FaceMetrics FontFace::metrics() const
    {
        DWRITE_FONT_METRICS m{};
        Face->GetMetrics(&m);
        return { m.designUnitsPerEm, m.ascent, m.descent, m.capHeight, m.xHeight, static_cast<std::uint16_t>(Face->GetWeight()), m.lineGap, static_cast<std::uint16_t>(Face->GetStyle()), static_cast<std::uint16_t>(Face->GetStretch()) };
    }

    bool FontFace::glyph(std::uint32_t unicode, float size, blackout::GlyphMetrics& result) const
    {
        if (!std::isfinite(size) || size <= 0 || unicode > 0x10FFFF || (unicode >= 0xD800 && unicode <= 0xDFFF))
            return false;
        UINT16 index{};
        DWRITE_GLYPH_METRICS metric{};
        if (FAILED(Face->GetGlyphIndices(&unicode, 1, &index)) || !index ||
            FAILED(Face->GetDesignGlyphMetrics(&index, 1, &metric)))
            return false;
        const float unit = size / metrics().UnitsPerEM;
        result = { index, metric.advanceWidth * unit, { metric.leftSideBearing * unit, (metric.topSideBearing - metric.verticalOriginY) * unit, (static_cast<float>(metric.advanceWidth) - metric.rightSideBearing) * unit, (static_cast<float>(metric.advanceHeight) - metric.bottomSideBearing - metric.verticalOriginY) * unit } };
        return true;
    }
}
