#include "FontFallback.hpp"
#include <wrl/implements.h>

namespace fonts
{
    namespace
    {
        using Microsoft::WRL::ClassicCom;
        using Microsoft::WRL::RuntimeClass;
        using Microsoft::WRL::RuntimeClassFlags;

        class FallbackChain final : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IDWriteFontFallback>
        {
        public:
            FallbackChain(ComPtr<IDWriteFontFallback> preferred, ComPtr<IDWriteFontFallback> system) :
                m_Preferred(std::move(preferred)),
                m_System(std::move(system))
            {
            }

            HRESULT STDMETHODCALLTYPE MapCharacters(IDWriteTextAnalysisSource* source, UINT32 position, UINT32 length, IDWriteFontCollection* collection, const WCHAR* family, DWRITE_FONT_WEIGHT weight, DWRITE_FONT_STYLE style, DWRITE_FONT_STRETCH stretch, UINT32* mappedLength, IDWriteFont** font, FLOAT* scale) noexcept override
            {
                auto status = m_Preferred->MapCharacters(source, position, length, collection, family, weight, style, stretch, mappedLength, font, scale);
                if (FAILED(status) || *font || !*mappedLength)
                    return status;
                const auto missing = *mappedLength;
                return m_System->MapCharacters(source, position, missing, collection, family, weight, style, stretch, mappedLength, font, scale);
            }

        private:
            ComPtr<IDWriteFontFallback> m_Preferred, m_System;
        };
    }

    ComPtr<IDWriteFontFallback> FontFallback::create(IDWriteFactory5& factory, const FontFace& font)
    {
        ComPtr<IDWriteFontFallbackBuilder> builder;
        ComPtr<IDWriteFontFallback> preferred, system;
        const DWRITE_UNICODE_RANGE all{ 0, 0x10FFFF };
        const WCHAR* family = font.Family.c_str();
        if (FAILED(factory.CreateFontFallbackBuilder(&builder)) || FAILED(builder->AddMapping(&all, 1, &family, 1, font.Collection.Get(), nullptr, nullptr, 1)) || FAILED(factory.GetSystemFontFallback(&system)))
            return {};
        const auto merged = builder->AddMappings(system.Get());
        if ((FAILED(merged) && merged != E_NOTIMPL) || FAILED(builder->CreateFontFallback(&preferred)))
            return {};
        if (merged == E_NOTIMPL)
            return Microsoft::WRL::Make<FallbackChain>(std::move(preferred), std::move(system));
        return preferred;
    }
}
