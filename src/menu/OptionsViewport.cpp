#include "OptionsViewport.hpp"
#include <algorithm>
#include <array>
#include <string_view>
namespace ui
{
    using namespace blackout::movie;
    namespace
    {
        struct TextFieldData
        {
            blackout::Padding<0x1c> BeforeVariable;
            blackout::GPointer<ClipName> Variable;
        };
        static_assert(offsetof(TextFieldData, Variable) == 0x1c);
        bool containsText(ClipHandle clip, std::string_view variable)
        {
            if (clipType(clip) == 0xf)
            {
                blackout::GPointer<TextFieldData> data(clip->Data.address());
                return data && data->Variable && data->Variable->Text == variable;
            }
            for (auto child = firstChild(clip); child; child = child->Next)
                if (containsText(child, variable))
                    return true;
            return false;
        }
    }
    bool OptionsViewport::bind(const blackout::MenuScript& script, Clip holder, bool title, std::span<const Clip> extra, std::span<const Clip> moved)
    {
        constexpr const char* stock[][3] = { { "ControllerSetup_Text" }, { "SoundSetup_Text" }, { "PictureSetup_Text" }, { "Playerprofile_Text" } };
        constexpr const char* pause[][3] = { { "ToggleCrouch", "ToggleCrouchOn_Text", "ToggleCrouchOff_Text" }, { "InvertLook", "InvertLookOn_Text", "InvertLookOff_Text" }, { "Vibration", "VibrationOn_Text", "VibrationOff_Text" }, { "SFXVolume", "Sound_Volume" }, { "MusicVolume", "Music_Volume" } };
        const auto* controls = title ? stock : pause;
        m_NativeCount = title ? std::size(stock) : std::size(pause);
        for (std::size_t i = 0; i < m_NativeCount; ++i)
        {
            Clip label(script.member(holder.address(), controls[i][0]));
            if (!blackout::movie::character(label))
                return false;
            if (std::ranges::find(moved, label) != moved.end())
                continue;
            auto& row = m_Rows.emplace_back(Row{ label, label->Transform.Y, 0, {} });
            for (const auto* name : controls[i])
                if (name)
                {
                    Clip part(script.member(holder.address(), name));
                    if (!blackout::movie::character(part))
                        return false;
                    row.Parts.push_back({ part, part->Transform.Y - row.Y });
                }
        }
        m_NativeCount = m_Rows.size();
        if (m_NativeCount == 0)
            return false;
        for (std::size_t i = 1; i < m_NativeCount; ++i) m_Rows[i - 1].Height = m_Rows[i].Y - m_Rows[i - 1].Y;
        m_Rows.back().Height = m_NativeCount > 1 ? m_Rows[m_NativeCount - 2].Height : 27.f;
        if (title)
            m_Height = m_Rows.back().Y - m_Rows.front().Y + 5 * m_Rows.back().Height;
        else
            for (auto part = firstChild(holder); part; part = part->Next)
                if (containsText(part, "$FE_SELECT"))
                {
                    m_Height = part->Transform.Y - m_Rows.front().Y;
                    break;
                }
        if (std::ranges::any_of(m_Rows, [&](const Row& r)
        {
            return r.Height <= 0 || r.Height > m_Height;
        }))
            return false;
        for (auto clip : extra) m_Rows.push_back({ clip, m_Rows.back().Y + m_Rows.back().Height, m_Rows.front().Height, { { clip, 0 } } });
        return true;
    }
    float OptionsViewport::offsetFor(const Row& row) const
    {
        float top = row.Y - m_Rows.front().Y;
        return std::clamp(m_Offset, top + row.Height - m_Height, top);
    }
    void OptionsViewport::prepare(Clip target)
    {
        auto found = std::ranges::find(m_Rows, target, &Row::Label);
        if (found != m_Rows.end())
            target->Transform.Y = found->Y - offsetFor(*found);
    }
    void OptionsViewport::place(Clip focus)
    {
        if (m_Rows.empty())
            return;
        auto found = std::ranges::find(m_Rows, focus, &Row::Label);
        if (found != m_Rows.end())
            m_Offset = offsetFor(*found);
        m_Visible.clear();
        const auto anchor = m_Rows.front().Label;
        m_Window.bind(anchor->Parent);
        for (std::size_t i = 0; i < m_Rows.size(); ++i)
        {
            auto& row = m_Rows[i];
            const float first = m_Rows.front().Y;
            const float last = first + m_Height - row.Height;
            const bool visible = ClipViewport::Range{ first, last }.contains(row.Y - m_Offset);
            for (const auto& part : row.Parts)
            {
                part.Handle->Transform.Y = row.Y - m_Offset + part.Offset;
                m_Window.place(part.Handle, { first + part.Offset, last + part.Offset });
                if (!visible || !row.Visible)
                    showClip(part.Handle, visible);
            }
            if (visible)
                m_Visible.push_back(row.Label);
            if (i >= m_NativeCount)
            {
                row.Label->Transform.X = anchor->Transform.X;
                std::ranges::copy(anchor->Colours, row.Label->Colours);
            }
            row.Visible = visible;
        }
    }
}
