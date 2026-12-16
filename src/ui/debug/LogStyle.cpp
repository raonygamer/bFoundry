#include <foundry/ui/debug/LogStyle.hpp>
#include <foundry/ui/debug/ToastStyle.hpp>

#include <bjit/Log.hpp>

namespace foundry::ui::debug
{
    namespace
    {
        /// Canvas RGBA used for source and category tags.
        using scene::Colour;
        /// Converts byte components to normalized overlay colour.
        ///
        /// @param red Red intensity.
        /// @param green Green intensity.
        /// @param blue Blue intensity.
        /// @param alpha Opacity.
        /// @return Canvas colour with the requested alpha.
        using scene::RGBA;

        constexpr Colour Cyan = RGBA(0x4F, 0xD8, 0xE8);         ///< The colour of bJIT's translations.
        constexpr Colour Magenta = RGBA(0xE0, 0x6C, 0xE8);      ///< The colour of Magnum's optimisations.
        constexpr Colour Amber = RGBA(0xF0, 0xB0, 0x40);        ///< The colour of bJIT's dropped translations, and mods' warnings.
        constexpr Colour Blue = RGBA(0x6A, 0x96, 0xF4);         ///< The colour of bJIT's linking.
        constexpr Colour Green = RGBA(0x8C, 0xE0, 0x6C);        ///< The colour of the title's own debug output.
        constexpr Colour Red = RGBA(0xF0, 0x5A, 0x5A);          ///< The colour of bKRNL's diagnostics, and mods' errors.
        constexpr Colour LightBlue = RGBA(0x9C, 0xBE, 0xFF);    ///< The colour of bKRNL's thread lines.
        constexpr Colour LightCyan = RGBA(0x9C, 0xEC, 0xEC);    ///< The colour of bKRNL's memory lines.
        constexpr Colour LightYellow = RGBA(0xF0, 0xE2, 0x96);  ///< The colour of bJIT's hooks and bKRNL's file lines.
        constexpr Colour LightMagenta = RGBA(0xF0, 0xA8, 0xF0); ///< The colour of bKRNL's section lines.
        constexpr Colour White = RGBA(0xE8, 0xE8, 0xE8);        ///< The colour of bRunner's own lines.
        constexpr Colour Mint = toast::Accent;                  ///< The colour of mods' lines.

        /// Styles a line of bJIT's by its category.
        ///
        /// @param category The line's bjit::LogCategory.
        /// @param text The line's text.
        /// @return The style, tagged "bJIT" in cyan for a category it does not know.
        LogStyle JIT(std::uint32_t category, std::string_view text) noexcept
        {
            switch (static_cast<bjit::LogCategory>(category))
            {
            case bjit::LogCategory::Translation:
                return { .Tag = "bJIT", .Message = text, .Tint = Cyan };
            case bjit::LogCategory::Optimization:
                return { .Tag = "Magnum", .Message = text, .Tint = Magenta };
            case bjit::LogCategory::Invalidation:
                return { .Tag = "bJIT drop", .Message = text, .Tint = Amber };
            case bjit::LogCategory::Linking:
                return { .Tag = "bJIT link", .Message = text, .Tint = Blue };
            case bjit::LogCategory::Hooks:
                return { .Tag = "bJIT hook", .Message = text, .Tint = LightYellow };
            }
            return { .Tag = "bJIT", .Message = text, .Tint = Cyan };
        }

        /// Styles a line of bKRNL's by its category.
        ///
        /// @param category The line's runner::KernelLog.
        /// @param text The line's text.
        /// @return The style, tagged "bKRNL" in red for a category it does not know.
        LogStyle Kernel(std::uint32_t category, std::string_view text) noexcept
        {
            switch (static_cast<runner::KernelLog>(category))
            {
            case runner::KernelLog::Debug:
                return { .Tag = "title", .Message = text, .Tint = Green };
            case runner::KernelLog::Diagnostics:
                return { .Tag = "bKRNL", .Message = text, .Tint = Red };
            case runner::KernelLog::Threads:
                return { .Tag = "threads", .Message = text, .Tint = LightBlue };
            case runner::KernelLog::Memory:
                return { .Tag = "memory", .Message = text, .Tint = LightCyan };
            case runner::KernelLog::Files:
                return { .Tag = "files", .Message = text, .Tint = LightYellow };
            case runner::KernelLog::Sections:
                return { .Tag = "sections", .Message = text, .Tint = LightMagenta };
            }
            return { .Tag = "bKRNL", .Message = text, .Tint = Red };
        }

        /// Styles a mod's line, "foundry: warning: ...", as Logger writes it: its source as the
        /// tag, warnings and errors in their colours.
        ///
        /// @param text The line's text.
        /// @return The style, tagged "mod" with the whole text for a line without a ": ".
        LogStyle Module(std::string_view text) noexcept
        {
            constexpr std::string_view Separator = ": ";
            const std::size_t end = text.find(Separator);
            if (end == std::string_view::npos)
            {
                return { .Tag = "mod", .Message = text, .Tint = Mint };
            }
            const std::string_view message = text.substr(end + Separator.size());
            Colour tint = Mint;
            if (message.starts_with("error: "))
            {
                tint = Red;
            }
            else if (message.starts_with("warning: "))
            {
                tint = Amber;
            }
            return { .Tag = text.substr(0, end), .Message = message, .Tint = tint };
        }
    }

    LogStyle LogStyle::Of(const runner::LogEntry& line) noexcept
    {
        switch (line.Source)
        {
        case runner::LogSource::JIT:
            return JIT(line.Category, line.Text);
        case runner::LogSource::Kernel:
            return Kernel(line.Category, line.Text);
        case runner::LogSource::Module:
            return Module(line.Text);
        case runner::LogSource::Runner:
            break;
        }
        return { .Tag = "bRunner", .Message = line.Text, .Tint = White };
    }

    void AppendCut(std::string& into, std::string_view text, std::size_t limit)
    {
        constexpr std::string_view Ellipsis = "...";
        if (text.size() <= limit)
        {
            into.append(text);
            return;
        }
        std::size_t end = limit > Ellipsis.size() ? limit - Ellipsis.size() : 0;
        // Not within a UTF-8 sequence.
        while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
        {
            end--;
        }
        into.append(text.substr(0, end));
        into.append(Ellipsis);
    }
}
