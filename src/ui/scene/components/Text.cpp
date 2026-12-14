#include <foundry/ui/scene/components/Text.hpp>

#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/Painter.hpp>

#include <cstddef>
#include <string_view>
#include <vector>

namespace foundry::ui::scene
{
    static_assert(SizingComponent<Text>, "Text must draw and size its node: NodeTree finds it by these member functions' names");

    namespace
    {
        constexpr char LineFeed = '\n';       ///< Explicit paragraph break in a wrapping field.
        constexpr char CarriageReturn = '\r'; ///< Control character discarded at line ends.
        constexpr char Space = ' ';           ///< Word boundary used for wrapping.

        /// Removes trailing spaces and carriage returns.
        ///
        /// @param line Candidate UTF-8 line.
        /// @return A view into the input ending at the last retained byte.
        std::string_view Trimmed(std::string_view line) noexcept
        {
            while (!line.empty() && (line.back() == CarriageReturn || line.back() == Space))
            {
                line.remove_suffix(1);
            }
            return line;
        }

        /// Breaks paragraphs into the longest whole-word lines that fit, retaining internal carriage returns for
        /// the font.
        ///
        /// @tparam Measure Callable measuring one UTF-8 line.
        /// @param text Text to split.
        /// @param width Maximum width before an additional word wraps.
        /// @param measure Returns a line's width in the same units.
        /// @return Line views borrowing the original text.
        template <typename Measure>
        std::vector<std::string_view> Wrap(std::string_view text, float width, const Measure& measure)
        {
            std::vector<std::string_view> lines;
            while (true)
            {
                const std::size_t feed = text.find(LineFeed);
                std::string_view paragraph = text.substr(0, feed);
                do
                {
                    while (!paragraph.empty() && paragraph.front() == Space)
                    {
                        paragraph.remove_prefix(1);
                    }
                    // The longest run of whole words that fits, or the first word alone.
                    std::size_t end = paragraph.find(Space);
                    if (end == std::string_view::npos)
                    {
                        end = paragraph.size();
                    }
                    while (end < paragraph.size())
                    {
                        std::size_t next = paragraph.find(Space, end + 1);
                        if (next == std::string_view::npos)
                        {
                            next = paragraph.size();
                        }
                        if (measure(Trimmed(paragraph.substr(0, next))) > width)
                        {
                            break;
                        }
                        end = next;
                    }
                    lines.push_back(Trimmed(paragraph.substr(0, end)));
                    paragraph.remove_prefix(end);
                }
                while (!Trimmed(paragraph).empty());
                if (feed == std::string_view::npos)
                {
                    return lines;
                }
                text.remove_prefix(feed + 1);
            }
        }

        /// Limits wrapped text by the top of each line.
        ///
        /// @param count Number of wrapped lines.
        /// @param size Distance between line tops.
        /// @param maxHeight Maximum vertical offset of a line top.
        /// @return Number of lines starting at or above the height limit, all for a nonpositive limit.
        std::size_t Shown(std::size_t count, float size, float maxHeight) noexcept
        {
            if (maxHeight <= 0.f)
            {
                return count;
            }
            std::size_t drawn = 0;
            while (drawn < count && static_cast<float>(drawn) * size <= maxHeight)
            {
                drawn++;
            }
            return drawn;
        }
    }

    std::vector<std::string_view> Text::GetLines(const NodeTree& tree) const
    {
        const TextMeasure* const measure = tree.GetSurface().Text;
        if (!measure || Value.empty())
        {
            return {};
        }
        if (WrapWidth <= 0.f)
        {
            return { Value };
        }
        return Wrap(Value, WrapWidth, [&](std::string_view line)
        {
            return measure->Width(line, Size, Font);
        });
    }

    Point Text::ContentSize(const NodeTree& tree) const
    {
        const TextMeasure* const measure = tree.GetSurface().Text;
        if (WrapWidth <= 0.f)
        {
            const float width = measure && !Value.empty() ? measure->Width(Value, Size, Font) : 0.f;
            return { width, Capitals && measure ? measure->Capitals(Size, Font).Height : Size };
        }
        const auto lines = GetLines(tree);
        return { WrapWidth, static_cast<float>(Shown(lines.size(), Size, MaxHeight)) * Size };
    }

    void Text::Draw(Painter& painter, Point size) const
    {
        if (Value.empty())
        {
            return;
        }
        if (WrapWidth <= 0.f)
        {
            const float width = Align.X != 0.f ? painter.Measure(Value, Size, Font) : 0.f;
            // The capitals in the box, or the line.
            const CapitalBand band = Capitals ? painter.Capitals(Size, Font) : CapitalBand{ 0.f, Size };
            painter.Text(Value, { Align.X * (size.X - width), Align.Y * (size.Y - band.Height) - band.Top }, Size, Tint, TextAlign::Left, Shadow, Font);
            return;
        }
        const std::vector<std::string_view> lines = Wrap(Value, WrapWidth, [&](std::string_view line)
        {
            return painter.Measure(line, Size, Font);
        });
        const std::size_t count = Shown(lines.size(), Size, MaxHeight);
        const float top = Align.Y * (size.Y - static_cast<float>(count) * Size);
        for (std::size_t index = 0; index < count; index++)
        {
            const float width = Align.X != 0.f ? painter.Measure(lines[index], Size, Font) : 0.f;
            const Point at = { Align.X * (size.X - width), top + static_cast<float>(index) * Size };
            painter.Text(lines[index], at, Size, Tint, TextAlign::Left, Shadow, Font);
        }
    }
}
