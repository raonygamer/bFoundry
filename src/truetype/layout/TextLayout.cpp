#include "TextLayout.hpp"
#include "FontFallback.hpp"
#include <cmath>
#include <optional>
#include <vector>
#include <windows.h>

namespace fonts
{
    namespace
    {
        std::optional<std::wstring> toWide(std::string_view text)
        {
            if (text.empty())
                return std::wstring{};
            if (text.size() > INT_MAX)
                return {};
            const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
            if (count <= 0)
                return {};
            std::wstring output(count, L'\0');
            if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), output.data(), count) != count)
                return {};
            return output;
        }

    }

    std::shared_ptr<TextLayout> TextLayout::create(const FontEngine& engine, std::shared_ptr<FontFace> font, std::shared_ptr<FontFace> fallback, std::string_view utf8, const blackout::TextLayoutOptions& o)
    {
        if (!font || !std::isfinite(o.Size) || o.Size <= 0 || !std::isfinite(o.Width) || o.Width < 0 || !std::isfinite(o.Height) || o.Height < 0 ||
            !std::isfinite(o.LetterSpacing) || !std::isfinite(o.LineHeight) || o.LineHeight < 0 || o.Horizontal > blackout::TextAlign::End || o.Vertical > blackout::TextAlign::End)
            return {};
        auto text = toWide(utf8), locale = toWide(o.Locale ? o.Locale : "");
        if (!text || !locale)
            return {};
        ComPtr<IDWriteTextFormat> format;
        if (FAILED(engine.factory()->CreateTextFormat(font->Family.c_str(), font->Collection.Get(), font->Face->GetWeight(), font->Face->GetStyle(), font->Face->GetStretch(), o.Size, locale->c_str(), &format)))
            return {};
        auto wrap = o.Wrap && o.Width > 0 ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP;
        if (FAILED(format->SetWordWrapping(wrap)))
            return {};
        if (o.LineHeight > 0)
        {
            auto metrics = font->metrics();
            const float baseline = o.LineHeight * metrics.Ascent / (metrics.Ascent + metrics.Descent);
            if (FAILED(format->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, o.LineHeight, baseline)))
                return {};
        }
        ComPtr<IDWriteTextLayout> base;
        auto result = std::make_shared<TextLayout>();
        if (FAILED(engine.factory()->CreateTextLayout(text->c_str(), static_cast<UINT32>(text->size()), format.Get(), o.Width > 0 ? o.Width : 1.e7f, o.Height > 0 ? o.Height : 1.e7f, &base)) || FAILED(base.As(&result->m_Layout)))
            return {};
        auto& layout = *result->m_Layout.Get();
        if (fallback)
        {
            auto mapping = FontFallback::create(*engine.factory(), *fallback);
            if (!mapping || FAILED(layout.SetFontFallback(mapping.Get())))
                return {};
        }
        if (o.LetterSpacing != 0 && FAILED(layout.SetCharacterSpacing(0, o.LetterSpacing, 0, { 0, static_cast<UINT32>(text->size()) })))
            return {};
        DWRITE_TEXT_METRICS m{};
        if (FAILED(layout.GetMetrics(&m)))
            return {};
        if (!o.Width && FAILED(layout.SetMaxWidth(m.widthIncludingTrailingWhitespace)))
            return {};
        if (!o.Height && FAILED(layout.SetMaxHeight(m.height)))
            return {};
        using blackout::TextAlign;
        if (FAILED(layout.SetTextAlignment(o.Horizontal == TextAlign::Start ? DWRITE_TEXT_ALIGNMENT_LEADING : o.Horizontal == TextAlign::Center ? DWRITE_TEXT_ALIGNMENT_CENTER
                                                                                                                                                : DWRITE_TEXT_ALIGNMENT_TRAILING)) ||
            FAILED(layout.SetParagraphAlignment(o.Vertical == TextAlign::Start ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : o.Vertical == TextAlign::Center ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER
                                                                                                                                                   : DWRITE_PARAGRAPH_ALIGNMENT_FAR)) ||
            FAILED(layout.GetMetrics(&m)))
            return {};
        DWRITE_OVERHANG_METRICS ink{};
        if (FAILED(layout.GetOverhangMetrics(&ink)))
            return {};
        std::vector<DWRITE_LINE_METRICS> lines(m.lineCount);
        UINT32 count{};
        if (FAILED(base->GetLineMetrics(lines.data(), m.lineCount, &count)))
            return {};
        result->m_Metrics = { m.width, m.widthIncludingTrailingWhitespace, m.height, lines.empty() ? 0 : lines.front().baseline + m.top, count, { -ink.left, -ink.top, m.layoutWidth + ink.right, m.layoutHeight + ink.bottom } };
        if (!GlyphPlacement::collect(*engine.factory(), layout, result->m_Runs))
            return {};
        result->m_Font = std::move(font);
        result->m_Fallback = std::move(fallback);
        return result;
    }
}
