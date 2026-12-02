#include "GlyphPlacement.hpp"
#include <wrl/implements.h>

namespace fonts
{
    namespace
    {
        class RunCollector final : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IDWriteTextRenderer>
        {
        public:
            RunCollector(IDWriteFactory5& factory, std::vector<GlyphRun>& result) :
                m_Factory(factory),
                m_Result(result)
            {
            }

            HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* disabled) noexcept override
            {
                *disabled = TRUE;
                return S_OK;
            }

            HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* transform) noexcept override
            {
                *transform = { 1, 0, 0, 1, 0, 0 };
                return S_OK;
            }

            HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* scale) noexcept override
            {
                *scale = 1;
                return S_OK;
            }

            HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN* run, const DWRITE_GLYPH_RUN_DESCRIPTION*, IUnknown*) noexcept override
            {
                if (!run || !run->fontFace)
                    return E_INVALIDARG;
                if (!run->glyphCount)
                    return S_OK;
                try
                {
                    GlyphRun saved{ run->fontFace, run->fontEmSize, run->isSideways != FALSE, {} };
                    saved.Glyphs.reserve(run->glyphCount);
                    std::vector<D2D1_POINT_2F> origins(run->glyphCount);
                    const auto hr = m_Factory.ComputeGlyphOrigins(run, { x, y }, origins.data());
                    if (hr == E_NOTIMPL && !run->isSideways && run->glyphAdvances)
                    {
                        const bool rtl = (run->bidiLevel & 1) != 0;
                        for (UINT32 i = 0; i < run->glyphCount; ++i)
                        {
                            const auto offset = run->glyphOffsets ? run->glyphOffsets[i] : DWRITE_GLYPH_OFFSET{};
                            if (rtl)
                                x -= run->glyphAdvances[i];
                            origins[i] = { x + (rtl ? -offset.advanceOffset : offset.advanceOffset), y - offset.ascenderOffset };
                            if (!rtl)
                                x += run->glyphAdvances[i];
                        }
                    }
                    else if (FAILED(hr))
                        return hr;
                    for (UINT32 i = 0; i < run->glyphCount; ++i)
                        saved.Glyphs.push_back({ origins[i].x, origins[i].y, run->glyphIndices[i] });
                    m_Result.emplace_back(std::move(saved));
                    return S_OK;
                }
                catch (...)
                {
                    return E_OUTOFMEMORY;
                }
            }

            HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*, IUnknown*) noexcept override
            {
                return E_NOTIMPL;
            }

            HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*, IUnknown*) noexcept override
            {
                return E_NOTIMPL;
            }

            HRESULT STDMETHODCALLTYPE DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL, BOOL, IUnknown*) noexcept override
            {
                return E_NOTIMPL;
            }

        private:
            IDWriteFactory5& m_Factory;
            std::vector<GlyphRun>& m_Result;
        };
    }

    bool GlyphPlacement::collect(IDWriteFactory5& factory, IDWriteTextLayout& layout, std::vector<GlyphRun>& result)
    {
        auto renderer = Microsoft::WRL::Make<RunCollector>(factory, result);
        return renderer && SUCCEEDED(layout.Draw(nullptr, renderer.Get(), 0, 0));
    }
}
