#include <foundry/ui/scene/components/Text.hpp>

#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/Painter.hpp>

#include <cstddef>
#include <string_view>
#include <vector>

namespace foundry::ui::scene
{
    namespace
    {
        constexpr char LineFeed = '\n';
        constexpr char CarriageReturn = '\r';
        constexpr char Space = ' ';

        // A line without the carriage returns and spaces at its end.
        std::string_view trimmed(std::string_view line) noexcept
        {
            while (!line.empty() && (line.back() == CarriageReturn || line.back() == Space))
            {
                line.remove_suffix(1);
            }
            return line;
        }

        // The lines of text, wrapped to width by measure, as the game breaks a wrapping
        // field's; carriage returns within a line are drawn as the font has them.
        template <typename Measure>
        std::vector<std::string_view> wrap(std::string_view text, float width, const Measure& measure)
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
                        if (measure(trimmed(paragraph.substr(0, next))) > width)
                        {
                            break;
                        }
                        end = next;
                    }
                    lines.push_back(trimmed(paragraph.substr(0, end)));
                    paragraph.remove_prefix(end);
                }
                while (!trimmed(paragraph).empty());
                if (feed == std::string_view::npos)
                {
                    return lines;
                }
                text.remove_prefix(feed + 1);
            }
        }

        // How many of count lines Size apart are drawn under maxHeight.
        std::size_t shown(std::size_t count, float size, float maxHeight) noexcept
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

    Point Text::contentSize(const NodeTree& tree) const
    {
        const TextMeasure* const measure = tree.surface().Text;
        if (WrapWidth <= 0.f)
        {
            const float width = measure && !Value.empty() ? measure->width(Value, Size, Font) : 0.f;
            return { width, Capitals && measure ? measure->capitals(Size, Font).Height : Size };
        }
        if (!measure || Value.empty())
        {
            return { WrapWidth, 0.f };
        }
        const std::vector<std::string_view> lines = wrap(Value, WrapWidth, [&](std::string_view line)
        {
            return measure->width(line, Size, Font);
        });
        return { WrapWidth, static_cast<float>(shown(lines.size(), Size, MaxHeight)) * Size };
    }

    void Text::draw(Painter& painter, Point size) const
    {
        if (Value.empty())
        {
            return;
        }
        if (WrapWidth <= 0.f)
        {
            const float width = Align.X != 0.f ? painter.measure(Value, Size, Font) : 0.f;
            // The capitals in the box, or the line.
            const CapitalBand band = Capitals ? painter.capitals(Size, Font) : CapitalBand{ 0.f, Size };
            painter.text(Value, { Align.X * (size.X - width), Align.Y * (size.Y - band.Height) - band.Top }, Size, Tint, TextAlign::Left, Shadow, Font);
            return;
        }
        const std::vector<std::string_view> lines = wrap(Value, WrapWidth, [&](std::string_view line)
        {
            return painter.measure(line, Size, Font);
        });
        const std::size_t count = shown(lines.size(), Size, MaxHeight);
        const float top = Align.Y * (size.Y - static_cast<float>(count) * Size);
        for (std::size_t index = 0; index < count; index++)
        {
            const float width = Align.X != 0.f ? painter.measure(lines[index], Size, Font) : 0.f;
            const Point at = { Align.X * (size.X - width), top + static_cast<float>(index) * Size };
            painter.text(lines[index], at, Size, Tint, TextAlign::Left, Shadow, Font);
        }
    }
}
