#include "ui/options/OptionsViewport.hpp"

#include "ui/MenuScript.hpp"
#include "ui/TextBindings.hpp"

#include <algorithm>

namespace blackout::ui::options
{
    namespace
    {
        // The pause menu's footer, which its rows end above.
        constexpr std::string_view Footer = "$FE_SELECT";
        // How many more rows than its own the title menu's box holds.
        constexpr float TitleSpareRows = 5.f;
        constexpr float Tolerance = .001f;
        constexpr std::uint32_t MostChildren = 256;

        bool valid(GPointer<apt::CIH> clip) noexcept
        {
            return clip && clip->Data != 0 && clip->Data != apt::CIH::NoData;
        }

        bool showsFooter(GPointer<apt::CIH> clip)
        {
            const GPointer<apt::TextInst> text = clip->text();
            return (text && text->VarValue.view() == Footer) || TextBindings::field(clip, Footer);
        }
    }

    bool OptionsViewport::bind(GPointer<apt::CIH> holder, const OptionLayout& layout, std::span<const GPointer<apt::CIH>> extra)
    {
        m_Rows.clear();
        for (std::size_t index = 0; index < layout.StockCount; ++index)
        {
            const auto& names = layout.Stock[index];
            const GPointer<apt::CIH> label = MenuScript::clip(holder.as<apt::Value>(), names[0]);
            if (!valid(label))
            {
                return false;
            }
            Row& row = m_Rows.emplace_back(Row{ label, label->Matrix.Y, 0.f, {} });
            for (const std::string_view name : names)
            {
                if (name.empty())
                {
                    continue;
                }
                const GPointer<apt::CIH> part = MenuScript::clip(holder.as<apt::Value>(), name);
                if (!valid(part))
                {
                    return false;
                }
                row.Parts.push_back({ part, part->Matrix.Y - row.Y });
            }
        }
        if (m_Rows.size() < 2)
        {
            return false;
        }
        for (std::size_t index = 1; index < m_Rows.size(); ++index)
        {
            m_Rows[index - 1].Height = m_Rows[index].Y - m_Rows[index - 1].Y;
        }
        m_Rows.back().Height = m_Rows[m_Rows.size() - 2].Height;
        m_Height = 0.f;
        if (!layout.Holder.empty())
        {
            m_Height = m_Rows.back().Y - m_Rows.front().Y + TitleSpareRows * m_Rows.back().Height;
        }
        else
        {
            GPointer<apt::CIH> part = holder->firstChild();
            for (std::uint32_t count = 0; part && count < MostChildren; ++count, part = part->Next)
            {
                if (showsFooter(part))
                {
                    m_Height = part->Matrix.Y - m_Rows.front().Y;
                    break;
                }
            }
        }
        if (std::ranges::any_of(m_Rows, [this](const Row& row)
        {
            return row.Height <= 0.f || row.Height > m_Height;
        }))
        {
            return false;
        }
        m_Anchor = m_Rows.front().Label;
        const float pitch = m_Rows.front().Height;
        float y = m_Rows.back().Y + m_Rows.back().Height;
        for (const GPointer<apt::CIH> clip : extra)
        {
            m_Rows.push_back({ clip, y, pitch, { { clip, 0.f } }, true, true });
            y += pitch;
        }
        m_Offset = 0.f;
        return true;
    }

    float OptionsViewport::offsetFor(const Row& row) const noexcept
    {
        const float top = row.Y - m_Rows.front().Y;
        return std::clamp(m_Offset, top + row.Height - m_Height, top);
    }

    void OptionsViewport::prepare(GPointer<apt::CIH> label)
    {
        const auto found = std::ranges::find(m_Rows, label, &Row::Label);
        if (found != m_Rows.end())
        {
            label->Matrix.Y = found->Y - offsetFor(*found);
        }
    }

    void OptionsViewport::place(GPointer<apt::CIH> label)
    {
        if (m_Rows.empty())
        {
            return;
        }
        if (const auto found = std::ranges::find(m_Rows, label, &Row::Label); found != m_Rows.end())
        {
            m_Offset = offsetFor(*found);
        }
        const float first = m_Rows.front().Y;
        for (Row& row : m_Rows)
        {
            const float y = row.Y - m_Offset;
            const bool shown = y >= first - Tolerance && y <= first + m_Height - row.Height + Tolerance;
            for (const Part& part : row.Parts)
            {
                part.Clip->Matrix.Y = y + part.Offset;
                if (!shown || !row.Shown)
                {
                    part.Clip->setVisible(shown);
                }
            }
            row.Shown = shown;
            if (row.Added)
            {
                row.Label->Matrix.X = m_Anchor->Matrix.X;
                row.Label->CXForm = m_Anchor->CXForm;
            }
        }
    }
}
