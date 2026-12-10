#include <foundry/ui/debug/LogStyle.hpp>

#include <bjit/Log.hpp>

namespace foundry::ui::debug
{
    namespace
    {
        using scene::Colour;
        using scene::rgba;

        constexpr Colour Cyan = rgba(0x4F, 0xD8, 0xE8);
        constexpr Colour Magenta = rgba(0xE0, 0x6C, 0xE8);
        constexpr Colour Amber = rgba(0xF0, 0xB0, 0x40);
        constexpr Colour Blue = rgba(0x6A, 0x96, 0xF4);
        constexpr Colour Green = rgba(0x8C, 0xE0, 0x6C);
        constexpr Colour Red = rgba(0xF0, 0x5A, 0x5A);
        constexpr Colour LightBlue = rgba(0x9C, 0xBE, 0xFF);
        constexpr Colour LightCyan = rgba(0x9C, 0xEC, 0xEC);
        constexpr Colour LightYellow = rgba(0xF0, 0xE2, 0x96);
        constexpr Colour LightMagenta = rgba(0xF0, 0xA8, 0xF0);
        constexpr Colour White = rgba(0xE8, 0xE8, 0xE8);
        constexpr Colour Mint = rgba(0x6F, 0xC8, 0x8C);

        LogStyle jit(std::uint32_t category, std::string_view text) noexcept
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
            case bjit::LogCategory::Coherence:
                return { .Tag = "bJIT coherence", .Message = text, .Tint = Red };
            case bjit::LogCategory::Comparison:
                // A notice is most often only tighter code.
                return { .Tag = "bJIT compare", .Message = text, .Tint = text.starts_with("notice: ") ? Green : Amber };
            case bjit::LogCategory::Throughput:
                return { .Tag = "bJIT throughput", .Message = text, .Tint = LightCyan };
            }
            return { .Tag = "bJIT", .Message = text, .Tint = Cyan };
        }

        LogStyle kernel(std::uint32_t category, std::string_view text) noexcept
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

        // "foundry: warning: ...", as Logger writes: its source as the tag, warnings and
        // errors in their colours.
        LogStyle module(std::string_view text) noexcept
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

    LogStyle LogStyle::of(const runner::LogLine& line) noexcept
    {
        switch (line.Source)
        {
        case runner::LogSource::JIT:
            return jit(line.Category, line.Text);
        case runner::LogSource::Kernel:
            return kernel(line.Category, line.Text);
        case runner::LogSource::Module:
            return module(line.Text);
        case runner::LogSource::Runner:
            break;
        }
        return { .Tag = "bRunner", .Message = line.Text, .Tint = White };
    }

    void appendCut(std::string& into, std::string_view text, std::size_t limit)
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
