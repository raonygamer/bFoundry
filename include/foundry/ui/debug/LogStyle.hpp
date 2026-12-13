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
    /// The bJIT log categories the log overlays ask for while shown: the blocks bJIT translates,
    /// what Magnum does to them and the translations it drops (not the exits it links, which come
    /// by the thousand).
    ///
    /// @see LogOverlays
    inline constexpr std::uint32_t WatchedJITLogs = bjit::LogCategory::Translation | bjit::LogCategory::Optimization | static_cast<std::uint32_t>(bjit::LogCategory::Invalidation);
    /// The bKRNL log categories the log overlays ask for while shown: all of them.
    inline constexpr std::uint32_t WatchedKernelLogs = runner::AllKernelLogs;

    /// How the log overlays show a line of bRunner's log feed: its tag, what follows it and
    /// their colour, by where it comes from, as --log colours them on a terminal.
    ///
    /// @note Tag and Message are static text or views into the line's text: a style must not
    /// outlive the line it was made from.
    struct FOUNDRY_API LogStyle
    {
        /// The short name of where the line comes from, such as "bJIT", "bKRNL" or a mod's name.
        std::string_view Tag;
        /// The text shown after the tag: the line's text, less the source a mod's line starts with.
        std::string_view Message;
        /// The colour of the tag and the message.
        scene::Colour Tint;

        /// Styles a line of the log feed by its source and category.
        ///
        /// bJIT's and bKRNL's lines are tagged and coloured by their category, a mod's line
        /// ("name: warning: ...", as Logger writes it) by its name, with warnings and errors in
        /// their own colours, and bRunner's own lines in white.
        ///
        /// @param line The line, which the style's views point into.
        /// @return The line's style.
        static LogStyle Of(const runner::LogEntry& line) noexcept;
    };

    /// Appends text to a string, cut to at most a number of bytes at a character's start, with
    /// "..." where it was cut.
    ///
    /// @param into The string appended to.
    /// @param text The UTF-8 text to append.
    /// @param limit The most bytes to append, the "..." included; a cut never splits a UTF-8
    /// sequence, so it may append fewer.
    /// @note With a @p limit below 3, a cut text still appends the whole "...".
    FOUNDRY_API void AppendCut(std::string& into, std::string_view text, std::size_t limit);
}
