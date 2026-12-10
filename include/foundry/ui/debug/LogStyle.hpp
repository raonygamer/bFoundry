#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <runner/LogFeed.hpp>

#include <bjit/Log.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace foundry::ui::debug
{
    // What the log overlays ask for while shown: the blocks bJIT translates, what Magnum does
    // to them, the translations it drops (not the exits it links, which come by the
    // thousand), what differs from coherence's and comparison's references, the
    // translator's throughput, and all of bKRNL's.
    inline constexpr std::uint32_t WatchedJITLogs = bjit::LogCategory::Translation | bjit::LogCategory::Optimization | static_cast<std::uint32_t>(bjit::LogCategory::Invalidation) | static_cast<std::uint32_t>(bjit::LogCategory::Coherence) | static_cast<std::uint32_t>(bjit::LogCategory::Comparison) | static_cast<std::uint32_t>(bjit::LogCategory::Throughput);
    inline constexpr std::uint32_t WatchedKernelLogs = runner::AllKernelLogs;

    // How the log overlays show a line of bRunner's log feed: its tag, what follows it and
    // their colour, by where it comes from, as --log colours them on a terminal.
    struct FOUNDRY_API LogStyle
    {
        // Static, or within the line's text, which it outlives no longer than the line.
        std::string_view Tag;
        std::string_view Message;
        scene::Colour Tint;

        static LogStyle of(const runner::LogLine& line) noexcept;
    };

    // Appends text to into, cut to at most limit bytes, at a character's start, with "..."
    // where it was cut.
    FOUNDRY_API void appendCut(std::string& into, std::string_view text, std::size_t limit);
}
