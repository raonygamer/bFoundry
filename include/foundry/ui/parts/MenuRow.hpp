#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/widgets/Component.hpp>
#include <foundry/ui/widgets/NodeTemplate.hpp>

#include <string>
#include <vector>

namespace foundry::ui::parts
{
    // A menu row's text as the movies draw their buttons: its label from the left, and a
    // value, where it has one, ending at Right, both in the game's font. Its widget is the
    // row's origin, where the selector sits on it. Highlighted, it grows and its text goes
    // to white as the movies' buttons do over their frames 1 to 9, and back as it loses the
    // highlight. Where the two do not fit, the value keeps its room, down to a share of
    // the row, and the text that does not fit scrolls across and back while the row is
    // highlighted. A row that cannot change now is greyed. On the title's thread.
    class FOUNDRY_API MenuRowView : public widgets::Component
    {
    public:
        // UTF-8.
        std::string Label;
        std::string Value;
        float Size = 15.f;
        // 0 for the menus' (ui::menuFont).
        scene::GameFont Font = 0;
        // Where the text's top left is, from the origin.
        scene::Point TextAt = { 2.f, -5.1f };
        // Where the value ends, from the origin, in its parent's units: it stays there as
        // the row grows.
        float Right = 300.f;
        // The text's colour unhighlighted, as drawn: the movies' green at half intensity.
        scene::Colour Idle = { 0x6F / 510.f, 0x91 / 510.f, 0x7C / 510.f, 1.f };
        // Its size by the movies' rows', which it grows from.
        float Scale = 1.f;
        // How far it grows highlighted.
        float Grow = 0.1f;
        // How highlighted it is and is going to be, 0 to 1, and how fast it goes, by the
        // movies' rate.
        float Level = 0.f;
        float Target = 0.f;
        float Speed = 1.f;
        bool Available = true;

        // Whether it has reached its target.
        bool settled() const noexcept
        {
            return Level == Target;
        }

        // Text too long for its room: the characters' ends, and what shows of it.
        struct Marquee
        {
            std::string Caption;
            std::vector<std::size_t> Bytes;
            std::vector<float> Ends;
            float Measured = 0.f;
            float X = 0.f;
            std::string Visible;
        };

    protected:
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;
        void layout() override;
        void draw(scene::Painter& painter) override;

    private:
        Marquee m_Label;
        Marquee m_Value;
        // Seconds highlighted with the same text, which the scrolling follows.
        float m_Scrolled = 0.f;
    };

    // A row of a menu: a widget at the row's origin with a MenuRowView.
    class FOUNDRY_API MenuRow : public widgets::NodeTemplate
    {
    public:
        std::string Label;
        std::string Value;
        float Right = 300.f;

        std::shared_ptr<widgets::Widget> construct(widgets::WidgetScene& scene) const override;
    };
}
