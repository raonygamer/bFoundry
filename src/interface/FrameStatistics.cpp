#include <foundry/interface/FrameStatistics.hpp>

#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/debug/Performance.hpp>
#include <foundry/interface/GameCanvas.hpp>
#include <foundry/ui/debug/ToastStyle.hpp>

#include <foundry/host/Presentation.hpp>
#include <foundry/host/render/Renderer.hpp>

#include <algorithm>
#include <format>
#include <iterator>

namespace foundry::interface
{
    namespace
    {
        namespace toast = ui::debug::toast;

        constexpr float Width = 336.f;                         ///< Panel width in reference pixels.
        constexpr float Left = 10.f;                           ///< Text inset.
        constexpr float Row = 19.f;                            ///< Baseline spacing.
        constexpr float Graph = 76.f;                          ///< Plot height.
        constexpr float Axis = 54.f;                           ///< Start of the bars after tick labels.
        constexpr float Budget = 1000.f / 60.f;                ///< One refresh at 60 Hz.
        constexpr auto Ink = ui::scene::RGBA(232, 244, 237);   ///< Value text.
        constexpr auto Muted = ui::scene::RGBA(167, 196, 187); ///< Axis labels.
    }

    void FrameHistory::Record(Clock::time_point now) noexcept
    {
        if (started && now > previous)
        {
            times[next] = std::chrono::duration<float, std::milli>(now - previous).count();
            next = (next + 1) % Capacity;
            count = std::min(count + 1, Capacity);
        }
        started = true;
        previous = now;
    }

    float FrameHistory::GetTime(unsigned column) const noexcept
    {
        return times[(next + column) % Capacity];
    }

    float FrameHistory::GetPercentile() const noexcept
    {
        if (!count)
            return 0;
        auto sorted = times;
        const auto rank = sorted.begin() + (count * 95 - 1) / 100;
        std::nth_element(sorted.begin(), rank, sorted.begin() + count);
        return *rank;
    }

    FrameStatistics::FrameStatistics(foundry::host::Presentation& output) noexcept :
        presentation(output)
    {
    }

    FrameStatistics::~FrameStatistics()
    {
        if (white)
            presentation.DestroyNativeImage(white);
    }

    void FrameStatistics::Reset() noexcept
    {
        history = {};
        refresh = {};
    }

    void FrameStatistics::Refresh()
    {
        const float p95 = history.GetPercentile();
        ceiling = 2 * Budget;
        while (ceiling < p95 * 1.1f && ceiling < 16 * Budget)
            ceiling *= 2;
        labels[0] = std::format("{:.1f}", ceiling);
        labels[1] = std::format("{:.1f}", ceiling * .5f);
        const float last = history.GetTime(FrameHistory::Capacity - 1);
        rows[0] = last ? std::format("{:.1f} ms   P95 {:.1f}", last, p95) : "";
        rows[1] = "CPU   --";
        rows[2] = "GPU   --";
        rows[3].clear();
        const auto* renderer = GetHost().Renderer;
        if (renderer)
        {
            const auto gpu = renderer->GetFrameTime();
            if (gpu.count() > 0)
                rows[2] = std::format("GPU   {:.2f} ms", std::chrono::duration<float, std::milli>(gpu).count());
        }
        const auto sample = GetRuntime().GetPerformance().GetLatest();
        if (!sample || sample->History.empty() || FrameHistory::Clock::now() - sample->History.back().Time > std::chrono::seconds(2))
            return;
        if (const auto cpu = sample->History.back().CPU)
            rows[1] = std::format("CPU   {:.2f} cores", *cpu * .01f);
        for (const auto& thread : sample->Threads)
        {
            if (thread.Runner && thread.Name == "Title Thread" && thread.Percent)
            {
                std::format_to(std::back_inserter(rows[1]), "   TITLE {:.0f}%", *thread.Percent);
                break;
            }
        }
        const auto& sensors = sample->Hardware;
        if (sensors.GPUBusy)
            std::format_to(std::back_inserter(rows[2]), "   {}%", *sensors.GPUBusy);
        if (sensors.GPUMHz && sensors.GPULimit)
            std::format_to(std::back_inserter(rows[2]), "  {}/{} MHz", *sensors.GPUMHz, *sensors.GPULimit);
        else if (sensors.GPUMHz)
            std::format_to(std::back_inserter(rows[2]), "   {} MHz", *sensors.GPUMHz);
        if (sensors.CPUDegrees)
            std::format_to(std::back_inserter(rows[3]), "CPU   {} C   ", *sensors.CPUDegrees);
        if (sensors.GPUDegrees)
            std::format_to(std::back_inserter(rows[3]), "GPU   {} C", *sensors.GPUDegrees);
        if (sensors.Heat)
            std::format_to(std::back_inserter(rows[3]), "HEAT  {:.0f}%   ", *sensors.Heat * 100.f);
        if (!sensors.Throttle.empty())
            std::format_to(std::back_inserter(rows[3]), "OS THROTTLE {}", sensors.Throttle);
    }

    void FrameStatistics::Draw(GameCanvas& canvas, text::NativeFont* font, std::string_view rate, float scale)
    {
        const auto now = FrameHistory::Clock::now();
        history.Record(now);
        if (now >= refresh)
        {
            Refresh();
            refresh = now + std::chrono::milliseconds(250);
        }
        const auto face = font ? ui::scene::TextFont(*font) : ui::scene::TextFont();
        const float top = (rows[3].empty() ? 3.f : 4.f) * Row + 14.f;
        const float height = top + Graph + 11.f;
        canvas.Rectangle(0, 0, Width * scale, height * scale, toast::Curtain);
        canvas.Rectangle(0, 0, toast::BarWidth * scale, height * scale, toast::Accent);
        for (float y : { top, top + Graph * .5f, top + Graph })
            canvas.Rectangle(Axis * scale, y * scale, (Width - Axis - Left) * scale, scale, ui::scene::RGBA(83, 112, 101));
        const float size = toast::TextSize * scale;
        canvas.Text(rate, Left * scale, 5 * scale, size, toast::Accent, false, face);
        float rateWidth = canvas.Measure(rate, size, face);
        if (rate.find(' ') == std::string_view::npos)
        {
            canvas.Text(" FPS", Left * scale + rateWidth, 5 * scale, size, toast::Accent, false, face);
            rateWidth += canvas.Measure(" FPS", size, face);
        }
        if (!rows[0].empty())
        {
            const float available = (Width - 3 * Left) * scale - rateWidth;
            const float detailSize = size * std::min(1.f, available / std::max(1.f, canvas.Measure(rows[0], size, face)));
            if (detailSize > 0)
                canvas.Text(rows[0], (Width - Left) * scale - canvas.Measure(rows[0], detailSize, face), 5 * scale, detailSize, Ink, false, face);
        }
        for (unsigned i = 1; i < rows.size(); ++i)
            if (!rows[i].empty())
                canvas.Text(rows[i], Left * scale, (5 + Row * static_cast<float>(i)) * scale, size, Ink, false, face);
        for (unsigned i = 0; i < labels.size(); ++i)
            canvas.Text(labels[i], Left * scale, (top + Graph * .5f * static_cast<float>(i) - 7) * scale, 13 * scale, Muted, false, face);
        canvas.Text("ms", Left * scale, (top + Graph - 10) * scale, 13 * scale, Muted, false, face);
        Plot(canvas, scale, top);
    }

    void FrameStatistics::Plot(GameCanvas& canvas, float scale, float top)
    {
        if (!white)
        {
            white = presentation.CreateNativeImage(1, 1);
            if (!white)
                return;
            constexpr std::uint32_t Pixel = 0xFFFFFFFF;
            presentation.UpdateNativeImage(white, std::as_bytes(std::span(&Pixel, 1)), sizeof(Pixel));
        }
        const auto [width, height] = canvas.GetViewport();
        const float x = scale * static_cast<float>(width) / canvas.GetWidth();
        const float y = scale * static_cast<float>(height) / 480.f;
        const float bottom = (top + Graph) * y;
        constexpr float Step = (Width - Axis - Left) / FrameHistory::Capacity;
        bars.clear();
        bars.reserve(6 * FrameHistory::Capacity);
        for (unsigned i = 0; i < FrameHistory::Capacity; ++i)
        {
            const float ms = history.GetTime(i);
            if (ms <= 0)
                continue;
            const float left = (Axis + Step * static_cast<float>(i)) * x;
            const float right = left + Step * x;
            const float high = bottom - std::min(ms / ceiling, 1.f) * Graph * y;
            std::uint32_t tint = 0xDD549636;
            if (ms > ceiling)
                tint = 0xFF3636DF;
            else if (ms > Budget * 1.05f)
                tint = 0xE42B7DBA;
            const foundry::host::render::NativeVertex a = { left, high, .5f, .5f, tint };
            const foundry::host::render::NativeVertex b = { right, high, .5f, .5f, tint };
            const auto base = (tint & 0x00FFFFFFu) | 0x38000000u;
            const foundry::host::render::NativeVertex c = { left, bottom, .5f, .5f, base };
            const foundry::host::render::NativeVertex d = { right, bottom, .5f, .5f, base };
            bars.insert(bars.end(), { a, b, c, c, b, d });
        }
        if (!bars.empty())
            presentation.DrawNative(white, bars, { 0, 0, static_cast<float>(width), static_cast<float>(height) });
    }
}
