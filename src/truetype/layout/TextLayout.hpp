#pragma once
#include "GlyphPlacement.hpp"

namespace fonts
{
    class TextLayout
    {
    public:
        static std::shared_ptr<TextLayout> create(const FontEngine& engine, std::shared_ptr<FontFace> font, std::shared_ptr<FontFace> fallback, std::string_view utf8, const blackout::TextLayoutOptions& options);

        const blackout::TextMetrics& metrics() const
        {
            return m_Metrics;
        }

        const std::vector<GlyphRun>& runs() const
        {
            return m_Runs;
        }

        IDWriteTextLayout2* native() const
        {
            return m_Layout.Get();
        }

    private:
        std::shared_ptr<FontFace> m_Font, m_Fallback;
        ComPtr<IDWriteTextLayout2> m_Layout;
        blackout::TextMetrics m_Metrics;
        std::vector<GlyphRun> m_Runs;
    };
}
