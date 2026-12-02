#include "CaptionRenderer.hpp"
#include "SubtitlePlayback.hpp"
#include "interface/settings/InterfaceSettings.hpp"
#include <algorithm>
#include <blackout/CaptionRenderer.hpp>

namespace subtitles
{
    CaptionRenderer CaptionRenderer::s_Instance;

    bool CaptionRenderer::prepare()
    {
        if (!presentation::InterfaceSettings::enabled())
            return false;
        m_Captions = subtitles::SubtitlePlayback::instance().current();
        if (!presentation::InterfaceSettings::enemies())
            m_Captions[1] = {};
        return m_Captions[0].ActiveCue || m_Captions[1].ActiveCue;
    }

    void CaptionRenderer::draw(const blackout::CaptionCanvas& canvas) const
    {
        const float scale = presentation::InterfaceSettings::scale() / 100.f;
        const float size = 14 * scale;
        const float emphasized = presentation::InterfaceSettings::emphasis() ? 1.12f * size : size;
        const float lineHeight = emphasized + 3 * scale;
        const float labelSize = 13 * scale;
        const float space = canvas.measure(" ", size);
        float bottom = 450;
        for (const auto& caption : m_Captions)
        {
            if (!caption.ActiveCue)
                continue;
            const auto& cue = *caption.ActiveCue;

            struct Line
            {
                size_t First, End;
                float Width;
            };

            std::vector<Line> lines;
            for (size_t i = 0; i < cue.Words.size(); ++i)
            {
                float w = canvas.measure(cue.Words[i].Text.c_str(), emphasized);
                if (lines.empty() || lines.back().Width + space + w > std::min(500.f, canvas.Width * 0.72f))
                    lines.push_back({ i, i, 0 });
                auto& line = lines.back();
                line.Width += (line.First == i ? 0 : space) + w;
                line.End = i + 1;
            }
            float y = bottom - lines.size() * lineHeight;
            float fade = std::clamp(std::min(caption.Elapsed - cue.Start, cue.End - caption.Elapsed) / 90.f, 0.f, 1.f);
            const char* name = caption.Speaker->c_str();
            const float nameWidth = canvas.measure(name, labelSize);
            const float top = *name ? y - labelSize - 2 * scale : y;
            // Fit a strip to each row of type, including the smaller speaker label.
            auto backdrop = [&](float rowWidth, float rowY, float typeSize)
            {
                if (!presentation::InterfaceSettings::background())
                    return;
                const float pad = 2 * scale;
                canvas.rectangle((canvas.Width - rowWidth) / 2 - pad, rowY - scale, rowWidth + 2 * pad, typeSize * 0.83f + 2 * scale, 0.035f, 0.48f * fade);
            };
            bottom = top - 8 * scale;
            if (*name)
            {
                backdrop(nameWidth, top, labelSize);
                canvas.text(name, (canvas.Width - nameWidth) / 2, top, labelSize, 0.40f, fade);
            }
            for (const auto& line : lines)
            {
                backdrop(line.Width, y, emphasized);
                float x = (canvas.Width - line.Width) / 2;
                for (size_t i = line.First; i < line.End; ++i)
                {
                    const auto& w = cue.Words[i];
                    const bool spoken = presentation::InterfaceSettings::emphasis() && w.Start <= caption.Elapsed && caption.Elapsed < w.End;
                    const float drawSize = spoken ? emphasized : size;
                    const float cell = canvas.measure(w.Text.c_str(), emphasized);
                    const float offset = cell * (1 - drawSize / emphasized) * 0.5f;
                    canvas.text(w.Text.c_str(), x + offset, y + (emphasized - drawSize) * 0.5f, drawSize, spoken ? 1.f : 0.40f, fade);
                    x += cell + space;
                }
                y += lineHeight;
            }
        }
    }

    bool CaptionRenderer::publish(const blackout::ModAPI& api)
    {
        static constexpr blackout::CaptionRenderer s_Renderer{
            []()
        {
            return s_Instance.prepare();
        },
            [](const blackout::CaptionCanvas& canvas)
        {
            s_Instance.draw(canvas);
        }
        };
        return api.publishService(blackout::CaptionService, &s_Renderer);
    }
}
