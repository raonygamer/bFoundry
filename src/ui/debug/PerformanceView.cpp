#include <foundry/Runtime.hpp>
#include <foundry/ui/debug/DebugWorkspace.hpp>
#include <foundry/ui/debug/PerformanceView.hpp>
#include <foundry/ui/scene/Painter.hpp>

#include <algorithm>
#include <format>

namespace foundry::ui::debug
{
    namespace
    {
        using namespace scene;

        constexpr auto Ink = RGBA(164, 202, 180);   ///< Standard captions.
        constexpr auto White = RGBA(243, 244, 240); ///< Current values.
        constexpr auto Gold = RGBA(239, 197, 120);  ///< Title counters.
        constexpr auto Dim = RGBA(37, 59, 53);      ///< Unoccupied bar background.
        constexpr float Row = 23.f;                 ///< Thread row height.
        constexpr float Top = 30.f;                 ///< Space for the thread list heading.

        /// @param size Panel extent.
        /// @return Number of complete thread rows available.
        std::size_t Capacity(Point size)
        {
            return static_cast<std::size_t>(std::max(0.f, (size.Y - Top) / Row));
        }

        /// @param bytes Resident or committed storage.
        /// @return Reading in binary units.
        std::string Memory(std::uint64_t bytes)
        {
            if (bytes < 1048576)
            {
                return std::format("{:.1f} KiB", static_cast<double>(bytes) / 1024.);
            }
            return std::format("{:.2f} MiB", static_cast<double>(bytes) / 1048576.);
        }

        /// @param value Percent of one logical core.
        /// @return Formatted reading or a marker during the first interval.
        std::string Percent(std::optional<float> value)
        {
            return value ? std::format("{:.1f}%", *value) : "--";
        }
    }

    void PerformanceView::Update(float wheel, Point size, std::string_view filter)
    {
        auto latest = GetRuntime().GetPerformance().GetLatest();
        if (Sample != latest || Query != filter)
        {
            if (Query != filter)
            {
                First = 0;
                Query = filter;
            }
            Sample = std::move(latest);
            Matches.clear();
            if (Sample && Mode != Display::Charts)
            {
                for (std::size_t i = 0; i < Sample->Threads.size(); ++i)
                {
                    const auto& thread = Sample->Threads[i];
                    if (MatchesFilter(thread.Name, filter) || MatchesFilter(std::to_string(thread.ID), filter))
                    {
                        Matches.push_back(i);
                    }
                }
            }
        }
        const std::size_t count = Matches.size();
        const std::size_t capacity = Capacity(size);
        Pinned = 0;
        while (Pinned < count && Pinned + 1 < capacity && Sample->Threads[Matches[Pinned]].Pinned)
        {
            ++Pinned;
        }
        const auto last = count > capacity ? count - capacity : 0;
        First = static_cast<std::size_t>(std::clamp(static_cast<float>(First) - wheel * 3.f, 0.f, static_cast<float>(last)));
    }

    void PerformanceView::Draw(Painter& painter, Point size) const
    {
        auto label = [&](Point at, std::string_view text, Colour colour = Ink, TextAlign align = TextAlign::Left)
        {
            painter.Text(text, at, 16.f, colour, align, false, Font);
        };
        if (!Sample || Sample->History.empty())
        {
            label({ 0, 8 }, "READING PROCESS COUNTERS...");
            return;
        }
        const auto& latest = Sample->History.back();
        const bool narrow = Mode == Display::Charts || size.X < 840.f;
        const float width = narrow ? size.X : size.X * .46f;
        if (Mode != Display::Threads)
        {
            const float gap = std::clamp((size.Y - 110.f) / 3.f, 48.f, 112.f);
            auto chart = [&](float y, std::string_view title, std::string_view value, Colour tint, float minimum, auto get)
            {
                label({ 0, y }, title, tint);
                label({ width, y }, value, White, TextAlign::Right);
                const float bottom = y + gap - 12.f;
                const float height = gap - 42.f;
                painter.Rectangle({ 0, y + 29.f, width, height }, RGBA(5, 12, 11));
                float peak = minimum;
                for (const auto& point : Sample->History)
                {
                    peak = std::max(peak, get(point));
                }
                float last = 0.f;
                for (const auto& point : Sample->History)
                {
                    const float age = std::chrono::duration<float>(latest.Time - point.Time).count();
                    const float right = width * (1.f - age / 30.f);
                    const float left = last > 0.f && right - last <= width / 60.f ? last : std::max(0.f, right - width / 120.f);
                    last = right;
                    const float reading = get(point);
                    if (reading <= 0)
                    {
                        continue;
                    }
                    const float bar = std::max(1.f, reading * height / peak);
                    painter.Rectangle({ left, bottom - bar, right - left, bar }, tint);
                }
            };
            chart(4.f, "PROCESS CPU  /  100% PER CORE", Percent(latest.CPU), Ink, 100.f, [](const auto& point)
            {
                return point.CPU.value_or(0.f);
            });
            chart(4.f + gap, "HOST RESIDENT", latest.Resident ? Memory(*latest.Resident) : "--", Ink, 1.f, [](const auto& point)
            {
                return static_cast<float>(point.Resident.value_or(0));
            });
            auto used = [](const auto& point)
            {
                return point.Heap ? point.Heap->Committed - point.Heap->Free : 0;
            };
            chart(4.f + gap * 2.f, "BLACK  /  CRT HEAP OCCUPIED", latest.Heap ? Memory(used(latest)) : "--", Gold, 1.f, [&](const auto& point)
            {
                return static_cast<float>(used(point));
            });
            const float footer = gap * 3.f;
            if (latest.Heap)
            {
                const auto& heap = *latest.Heap;
                label({ 0, footer }, std::format("0x{:08X}    {} SEGMENTS    {} LARGE BLOCKS", heap.Address, heap.Segments, heap.LargeBlocks), Gold);
                label({ 0, footer + 24.f }, std::format("{} COMMITTED    {} FREE", Memory(heap.Committed), Memory(heap.Free)));
                label({ 0, footer + 48.f }, std::format("{} RESERVED    /    INCLUDES METADATA", Memory(heap.Reserved)));
            }
            label({ 0, footer + 78.f }, "30 SECONDS    /    AUTO SCALE    /    LIVE");
            if (narrow)
            {
                return;
            }
        }
        constexpr auto Magenta = RGBA(242, 145, 206);
        const float x = Mode == Display::Threads ? 0.f : width + 40.f;
        const float bar = std::clamp((size.X - x - 352.f) * .6f, 58.f, 140.f);
        const float cpu = size.X - bar - 10.f;
        const float tid = cpu - 80.f;
        label({ x, 4 }, "HOST THREADS");
        label({ tid, 4 }, "TID", Ink, TextAlign::Right);
        label({ cpu, 4 }, "CPU", Ink, TextAlign::Right);
        label({ size.X, 4 }, std::format("{}/{}", Matches.size(), Sample->Threads.size()), Ink, TextAlign::Right);
        const auto end = std::min(Capacity(size), Matches.size() - First);
        for (std::size_t row = 0; row < end; ++row)
        {
            const auto& thread = Sample->Threads[Matches[row < Pinned ? row : row + First]];
            const float y = Top + Row * static_cast<float>(row);
            const auto colour = thread.Runner ? Magenta : White;
            painter.PushClip({ x, y, tid - x - 87.f, Row });
            label({ x, y }, thread.Name.empty() ? "(unnamed)" : thread.Name, colour);
            painter.PopClip();
            label({ tid, y }, std::to_string(thread.ID), Ink, TextAlign::Right);
            label({ cpu, y }, Percent(thread.Percent), White, TextAlign::Right);
            const float load = std::clamp(thread.Percent.value_or(0.f) / 100.f, 0.f, 1.f);
            painter.Rectangle({ size.X - bar, y + 6.f, bar, 7.f }, Dim);
            painter.Rectangle({ size.X - bar, y + 6.f, bar * load, 7.f }, thread.Runner ? Magenta : Ink);
            if (row + 1 == Pinned)
            {
                painter.Rectangle({ x, y + Row - 3.f, size.X - x, 1.f }, Dim);
            }
        }
        if (Matches.empty())
        {
            label({ x, Top }, "NO MATCHING THREADS");
        }
    }
}
