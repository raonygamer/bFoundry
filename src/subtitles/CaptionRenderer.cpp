#include "Features.hpp"
#include <blackout/CaptionRenderer.hpp>
#include "game/subtitles.h"
#include <algorithm>

namespace {
std::array<subtitles::Caption, 2> s_Captions;

bool Prepare(bool includeEnemies) {
    s_Captions = subtitles::Current();
    if (!includeEnemies) s_Captions[1] = {};
    return s_Captions[0].cue || s_Captions[1].cue;
}

void Draw(const blackout::CaptionCanvas& canvas) {
    const float scale = std::clamp(canvas.ScalePercent, 80u, 150u) / 100.f;
    const float size = 14 * scale;
    const float emphasized = canvas.Emphasis ? 1.12f * size : size;
    const float lineHeight = emphasized + 3 * scale;
    const float labelSize = 13 * scale;
    const float space = canvas.Measure(canvas.Context, " ", size);
    float bottom = 450;
    for (const auto& caption : s_Captions) {
        if (!caption.cue) continue;
        const auto& cue = *caption.cue;
        struct Line { size_t first, end; float width; };
        std::vector<Line> lines;
        for (size_t i = 0; i < cue.words.size(); ++i) {
            float w = canvas.Measure(canvas.Context, cue.words[i].text.c_str(), emphasized);
            if (lines.empty() || lines.back().width + space + w > std::min(500.f, canvas.Width * 0.72f))
                lines.push_back({i, i, 0});
            auto& line = lines.back();
            line.width += (line.first == i ? 0 : space) + w;
            line.end = i + 1;
        }
        float y = bottom - lines.size() * lineHeight;
        float fade = std::clamp(std::min(caption.elapsed - cue.start, cue.end - caption.elapsed) / 90.f, 0.f, 1.f);
        const char* name = caption.speaker->c_str();
        const float nameWidth = canvas.Measure(canvas.Context, name, labelSize);
        const float top = *name ? y - labelSize - 2 * scale : y;
        // Fit a strip to each row of type, including the smaller speaker label.
        auto backdrop = [&](float rowWidth, float rowY, float typeSize) {
            if (!canvas.Background) return;
            const float pad = 2 * scale;
            canvas.Rectangle(canvas.Context, (canvas.Width - rowWidth) / 2 - pad, rowY - scale,
                              rowWidth + 2 * pad, typeSize * 0.83f + 2 * scale, 0.035f, 0.48f * fade);
        };
        bottom = top - 8 * scale;
        if (*name) {
            backdrop(nameWidth, top, labelSize);
            canvas.Text(canvas.Context, name, (canvas.Width - nameWidth) / 2, top, labelSize, 0.40f, fade);
        }
        for (const auto& line : lines) {
            backdrop(line.width, y, emphasized);
            float x = (canvas.Width - line.width) / 2;
            for (size_t i = line.first; i < line.end; ++i) {
                const auto& w = cue.words[i];
                const bool spoken = canvas.Emphasis && w.start <= caption.elapsed && caption.elapsed < w.end;
                const float drawSize = spoken ? emphasized : size;
                const float cell = canvas.Measure(canvas.Context, w.text.c_str(), emphasized);
                const float offset = cell * (1 - drawSize / emphasized) * 0.5f;
                canvas.Text(canvas.Context, w.text.c_str(), x + offset, y + (emphasized - drawSize) * 0.5f,
                         drawSize, spoken ? 1.f : 0.40f, fade);
                x += cell + space;
            }
            y += lineHeight;
        }
    }
}

constexpr blackout::CaptionRenderer s_Renderer{Prepare, Draw};
}

bool RegisterCaptionRenderer(const blackout::ModAPI* api) {
    return api->PublishService(api->Owner, blackout::CaptionService, &s_Renderer);
}
