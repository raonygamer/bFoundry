#include <foundry/ui/parts/MenuRow.hpp>

#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/widgets/Widget.hpp>
#include <foundry/ui/widgets/WidgetScene.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::ui::parts
{
    namespace
    {
        // The movies' buttons highlight over 9 of their frames, at 30 a second.
        constexpr float HighlightSeconds = 9.f / 30.f;
        // The share of its colour a row that cannot change now is drawn at.
        constexpr float Greyed = 0.45f;
        // The gap between label and value, and the share of the room the value keeps.
        constexpr float Gap = 10.f;
        constexpr float LeastValueShare = 0.45f;
        // How text too long for its room scrolls: its speed, and its pause at each end.
        constexpr float ScrollSpeed = 25.f;
        constexpr float ScrollHold = 1.f;
        constexpr float Tolerance = 0.001f;

        // Measures caption's characters' ends where it has changed.
        void measure(MenuRowView::Marquee& text, std::string_view caption, const scene::Painter& painter, float size, scene::GameFont font)
        {
            if (!text.Ends.empty() && caption == text.Caption && text.Measured == size)
            {
                return;
            }
            text.Caption = caption;
            text.Measured = size;
            text.Bytes.assign(1, 0);
            text.Ends.assign(1, 0.f);
            for (std::size_t index = 1; index <= caption.size(); ++index)
            {
                // At each character's end: past its UTF-8 continuation bytes.
                if (index < caption.size() && (static_cast<unsigned char>(caption[index]) & 0xC0) == 0x80)
                {
                    continue;
                }
                text.Bytes.push_back(index);
                text.Ends.push_back(std::max(text.Ends.back(), painter.measure(caption.substr(0, index), size, font)));
            }
        }

        // What shows of text between begin and end, and where, scrolled by seconds.
        void place(MenuRowView::Marquee& text, float begin, float end, float seconds, bool right)
        {
            const float room = std::max(0.f, end - begin);
            const float width = text.Ends.back();
            if (width <= room)
            {
                text.X = right ? end - width : begin;
                text.Visible = text.Caption;
                return;
            }
            // Across and back, holding at each end.
            const float travel = width - room;
            const float leg = ScrollHold + travel / ScrollSpeed;
            const float phase = std::fmod(seconds, 2.f * leg);
            const float forward = std::clamp((phase - ScrollHold) * ScrollSpeed, 0.f, travel);
            const float backward = std::clamp((2.f * leg - phase) * ScrollSpeed, 0.f, travel);
            const float offset = std::min(forward, backward);
            const auto first = static_cast<std::size_t>(std::lower_bound(text.Ends.begin(), text.Ends.end(), offset - Tolerance) - text.Ends.begin());
            const auto past = static_cast<std::size_t>(std::upper_bound(text.Ends.begin() + static_cast<std::ptrdiff_t>(first), text.Ends.end(), offset + room + Tolerance) - text.Ends.begin());
            const std::size_t last = std::max(first, past == 0 ? 0 : past - 1);
            text.X = begin + text.Ends[first] - offset;
            text.Visible.assign(text.Caption, text.Bytes[first], text.Bytes[last] - text.Bytes[first]);
        }
    }

    void MenuRowView::update(const scene::FrameTime& time, scene::SceneInput&)
    {
        const float step = time.Delta * Speed / HighlightSeconds;
        Level = Level < Target ? std::min(Target, Level + step) : std::max(Target, Level - step);
        m_Scrolled = Target > 0.f ? m_Scrolled + time.Delta : 0.f;
    }

    void MenuRowView::layout()
    {
        const float scale = Scale * (1.f + Grow * Level);
        widget().Scale = { scale, scale };
    }

    void MenuRowView::draw(scene::Painter& painter)
    {
        if (m_Label.Caption != Label || m_Value.Caption != Value)
        {
            m_Scrolled = 0.f;
        }
        const scene::GameFont font = Font != 0 ? Font : menuFont().address();
        if (font == 0)
        {
            return;
        }
        measure(m_Label, Label, painter, Size, font);
        measure(m_Value, Value, painter, Size, font);
        // The value ends at Right however much the row has grown.
        const float right = Right / std::max(widget().Scale.X, Tolerance);
        const float room = right - TextAt.X;
        const float available = std::max(0.f, room - Gap);
        const float valueWidth = std::min(m_Value.Ends.back(), std::max(available * LeastValueShare, available - m_Label.Ends.back()));
        place(m_Label, TextAt.X, Value.empty() ? right : right - Gap - valueWidth, m_Scrolled, false);
        place(m_Value, right - valueWidth, right, m_Scrolled, true);
        // As the movies' buttons' colour transform: the colour by 1 - level, white added by
        // level.
        const float shade = Available ? 1.f : Greyed;
        scene::Colour colour = Idle;
        for (int index = 0; index < 3; ++index)
        {
            colour[index] = std::min(1.f, (Idle[index] * (1.f - Level) + Level) * shade);
        }
        painter.text(m_Label.Visible, { m_Label.X, TextAt.Y }, Size, colour, scene::TextAlign::Left, false, font);
        if (!m_Value.Visible.empty())
        {
            painter.text(m_Value.Visible, { m_Value.X, TextAt.Y }, Size, colour, scene::TextAlign::Left, false, font);
        }
    }

    std::shared_ptr<widgets::Widget> MenuRow::construct(widgets::WidgetScene& scene) const
    {
        std::shared_ptr<widgets::Widget> root = scene.create("row");
        MenuRowView& view = root->addComponent<MenuRowView>();
        view.Label = Label;
        view.Value = Value;
        view.Right = Right;
        return root;
    }
}
