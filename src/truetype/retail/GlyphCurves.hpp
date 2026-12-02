#pragma once
#include "truetype/fonts/FontEngine.hpp"
#include <d2d1.h>
#include <vector>
#include <wrl/implements.h>

namespace retail
{
    struct Quadratic
    {
        D2D1_POINT_2F Start, Control, End;
    };

    class GlyphCurves final : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, ID2D1SimplifiedGeometrySink>
    {
    public:
        static constexpr float Em = 2048.f;
        bool read(IDWriteFontFace& face, std::uint16_t index);

        const std::vector<Quadratic>& segments() const
        {
            return m_Segments;
        }

        void STDMETHODCALLTYPE SetFillMode(D2D1_FILL_MODE) noexcept override
        {
        }

        void STDMETHODCALLTYPE SetSegmentFlags(D2D1_PATH_SEGMENT) noexcept override
        {
        }

        void STDMETHODCALLTYPE BeginFigure(D2D1_POINT_2F start, D2D1_FIGURE_BEGIN) noexcept override;
        void STDMETHODCALLTYPE AddLines(const D2D1_POINT_2F* points, UINT32 count) noexcept override;
        void STDMETHODCALLTYPE AddBeziers(const D2D1_BEZIER_SEGMENT* curves, UINT32 count) noexcept override;
        void STDMETHODCALLTYPE EndFigure(D2D1_FIGURE_END end) noexcept override;

        HRESULT STDMETHODCALLTYPE Close() noexcept override
        {
            return m_Result;
        }

    private:
        void append(D2D1_POINT_2F control, D2D1_POINT_2F end);
        D2D1_POINT_2F m_Start{}, m_Current{};
        std::vector<Quadratic> m_Segments;
        HRESULT m_Result = S_OK;
    };
}
