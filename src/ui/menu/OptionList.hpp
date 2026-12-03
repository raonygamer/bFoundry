#pragma once
#include "../animation/ClipViewport.hpp"
#include "../animation/RowReveal.hpp"
#include "OptionColumns.hpp"
#include "OptionLayout.hpp"
#include <blackout/MenuGlyphs.hpp>
#include <blackout/OptionGroup.hpp>
#include <blackout/OptionRowCommands.hpp>
#include <blackout/OptionScreen.hpp>
#include <blackout/OptionWidgets.hpp>
#include <blackout/RetailOptionRows.hpp>
#include <optional>
#include <vector>

namespace ui
{
    using namespace blackout::movie;

    class OptionList
    {
    public:
        void restoreFocus(std::size_t index)
        {
            m_InitialFocus = index;
        }

        bool commit(const blackout::MenuFrame& frame);
        bool layout(const blackout::MenuFrame& frame, RowReveal& reveal);

        // what the rows hang from, and the clips of their values
        std::uint32_t holder() const
        {
            return m_Holder;
        }

        std::vector<std::uint32_t> values() const;
        // the focused row among the screen's own rows
        std::optional<std::size_t> focused(const blackout::MenuScript& script) const;
        bool draw(const blackout::MenuScript& script, const blackout::OptionScreen& screen, const OptionLayout& layout, const char* backPage, const blackout::RetailOptionRows* native, const blackout::MenuFont* metrics, const blackout::TextPresentation* captions, const blackout::OptionWidgets* widgets, const blackout::MenuGlyphs* glyphs, const blackout::OptionRowCommands* commands, const blackout::OptionLinks* links, std::size_t& selected);

    private:
        struct Row
        {
            blackout::GPointer<Clip> Name, Value;
            std::uint32_t Button{};
            float ValueOffset{};
            std::size_t Line{};
            blackout::FlashText Label, Setting;
            OptionColumns Columns;
            float Progress{ -1.f };
        };

        bool build(const blackout::MenuScript& script, const blackout::OptionScreen& screen, std::uint32_t holder, std::uint32_t menu, const char* backPage, const blackout::RetailOptionRows* native);
        bool input(const blackout::MenuScript& script, const blackout::OptionScreen& screen, std::uint32_t menu, const blackout::OptionRowCommands* commands, const blackout::OptionLinks* links, std::size_t& selected);
        void render(const blackout::MenuScript& script, const blackout::OptionScreen& screen, const blackout::MenuFont* metrics, const blackout::TextPresentation* captions, std::uint32_t focus, const blackout::OptionWidgets* widgets, const blackout::MenuGlyphs* glyphs);
        ClipViewport m_Window;
        blackout::movie::ClipHandle m_Selector;
        const OptionLayout* m_Layout{};
        std::uint32_t m_Font{};
        std::vector<Row> m_Rows;
        void place();
        void placeBars();
        std::size_t topFor(std::size_t index) const;
        static constexpr std::size_t s_VisibleRows = 8;
        blackout::GPointer<Clip> m_Anchor;
        std::uint32_t m_Holder{};
        std::size_t m_Count{}, m_NativeCount{}, m_Top{}, m_InitialFocus{};
        float m_Room{};
    };
}
