#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/ui/TextBindings.hpp>
#include <blackout/ui/animation/MenuFrame.hpp>
#include <blackout/ui/options/FullscreenScenes.hpp>

#include <blackout/GPointer.hpp>

#include <array>
#include <cstddef>
#include <string_view>

namespace blackout::i18n
{
    class Captions;
}

namespace blackout::ui
{
    class MenuScript;
}

namespace blackout::ui::mods
{
    // The MODS page's clips in the options page's movie: a list of rows, each a mod's name
    // and its state, the focused mod's details beside it, the commands' legends, and the
    // dialogs' lines and buttons, over the page's backdrop. Each is a copy of the page's row
    // label, showing a text of the runtime's. On the title's thread.
    class BLACKOUT_API BrowserView
    {
    public:
        enum Field : std::size_t
        {
            Title,
            // The first of DetailCount detail lines.
            Detail,
            Toggle = 11,
            Confirm,
            Back,
            Select,
            Import,
            Warning,
            Message,
            Restart,
            Cancel,
            Accept,
            FieldCount
        };

        static constexpr std::size_t MaxRows = 8;
        static constexpr std::size_t DetailCount = 10;

        explicit BrowserView(i18n::GameText& text, const i18n::Captions& captions) noexcept :
            m_Texts(text),
            m_Captions(captions)
        {
        }

        // Makes the clips in movie, count rows of them shown, the first focused: false
        // where they cannot be.
        bool build(const options::SceneMovie& movie, MenuScript& script, std::size_t count);
        // Shows count rows.
        void resize(MenuScript& script, std::size_t count);
        // Places the clips on the stage, inset its sides' widening, the details of a dialog
        // or from line detailOffset, and gives the rows that reveal.
        void layout(const animation::MenuFrame& frame, options::SceneRows& rows, float inset, bool dialog, std::size_t detailOffset);

        void row(std::size_t slot, std::string_view name, std::string_view status);
        // Shows value in field, in the player's language where localized.
        void text(Field field, std::string_view value, bool localized = false);

        // The row of the button focus, or count() where it is none of them.
        std::size_t slot(GPointer<apt::Value> focus) const noexcept;

        std::size_t count() const noexcept
        {
            return m_Count;
        }

        GPointer<apt::Value> button(std::size_t slot) const noexcept
        {
            return m_Names[slot].Clip.as<apt::Value>();
        }

        GPointer<apt::CIH> field(Field field) const noexcept
        {
            return m_Fields[field].Clip;
        }

    private:
        struct TextClip
        {
            GPointer<apt::CIH> Clip;
            TextBindings::Binding Text;
        };

        void prepareBackdrop(const animation::MenuFrame& frame);
        bool retained(GPointer<apt::CIH> clip) const noexcept;

        TextBindings m_Texts;
        const i18n::Captions& m_Captions;
        std::array<TextClip, MaxRows> m_Names{};
        std::array<TextClip, MaxRows> m_Values{};
        std::array<TextClip, FieldCount> m_Fields{};
        std::array<GPointer<apt::CIH>, MaxRows> m_Rows{};
        std::size_t m_Count = 0;
        GPointer<apt::CIH> m_Holder, m_Main, m_Anchor, m_Backdrop, m_Selector;
        apt::Bounds m_Bounds{};
        bool m_Title = false;
        bool m_Measured = false;
        // Whether a failed build has been reported since the last that succeeded.
        bool m_Reported = false;
    };
}
