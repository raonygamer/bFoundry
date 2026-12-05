#include "ui/options/OptionCatalog.hpp"

#include <algorithm>
#include <utility>

namespace blackout::ui::options
{
    OptionRow::OptionRow(std::string label, std::variant<Toggle, Range> kind) :
        m_Label(std::move(label)),
        m_Kind(std::move(kind))
    {
    }

    OptionRow OptionRow::toggle(std::string label, std::function<bool()> read, std::function<void(bool)> write)
    {
        return OptionRow(std::move(label), Toggle{ std::move(read), std::move(write) });
    }

    OptionRow OptionRow::range(std::string label, std::int32_t least, std::int32_t most, std::int32_t step, std::string unit, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write)
    {
        return OptionRow(std::move(label), Range{ least, std::max(least, most), std::max(step, 1), std::move(unit), std::move(read), std::move(write) });
    }

    std::string OptionRow::value() const
    {
        if (const auto* toggle = std::get_if<Toggle>(&m_Kind))
        {
            return toggle->Read() ? "ON" : "OFF";
        }
        const auto& range = std::get<Range>(m_Kind);
        return std::to_string(range.Read()) + range.Unit;
    }

    bool OptionRow::step(int direction)
    {
        if (std::holds_alternative<Toggle>(m_Kind))
        {
            return press();
        }
        auto& range = std::get<Range>(m_Kind);
        const std::int32_t current = range.Read();
        // To the next step's multiple from least, so that a value set outside the steps
        // joins them.
        const std::int32_t offset = current - range.Least;
        std::int32_t next = direction > 0 ? range.Least + (offset / range.Step + 1) * range.Step : range.Least + ((offset + range.Step - 1) / range.Step - 1) * range.Step;
        next = std::clamp(next, range.Least, range.Most);
        if (next == current)
        {
            return false;
        }
        range.Write(next);
        return true;
    }

    bool OptionRow::press()
    {
        if (auto* toggle = std::get_if<Toggle>(&m_Kind))
        {
            toggle->Write(!toggle->Read());
            return true;
        }
        return false;
    }

    void OptionCatalog::add(OptionPage page)
    {
        m_Pages.push_back(std::move(page));
    }
}
