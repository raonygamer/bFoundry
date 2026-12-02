#pragma once
#include <array>
#include <blackout/FlashClip.hpp>
#include <blackout/FullscreenPage.hpp>
#include <blackout/MenuFont.hpp>
#include <blackout/MenuGlyphs.hpp>
#include <blackout/NativeStage.hpp>
#include <string>
#include <vector>

namespace runtime
{
    class BrowserView
    {
    public:
        using Clip = blackout::movie::ClipHandle;

        enum Field : std::size_t
        {
            Title,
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

        static constexpr std::size_t MaxRows = 8, DetailCount = 10;
        bool build(const blackout::FullscreenMovie&, const blackout::MenuScript&, std::size_t count);
        void resize(const blackout::MenuScript&, std::size_t count);
        void layout(const blackout::MenuFrame&, blackout::MenuRowLayout&, const blackout::NativeStage&, float inset, bool action, bool dialog, std::size_t detailOffset);
        void row(const blackout::MenuScript&, std::size_t slot, const char* name, const char* status);
        void text(const blackout::MenuScript&, Field field, const char* value, bool localized = false);
        void legend(const blackout::MenuScript&, const blackout::MenuGlyphs&, Field, const char* label, const char* icon);
        std::size_t slot(std::uint32_t focus) const;

        std::size_t count() const
        {
            return m_Count;
        }

        std::uint32_t button(std::size_t slot) const
        {
            return m_Names[slot].Handle.address();
        }

        std::uint32_t field(Field i) const
        {
            return m_Fields[i].Handle.address();
        }

        int legend(std::uint32_t clip) const;

    private:
        struct TextClip
        {
            Clip Handle{};
            blackout::FlashText Text{};
        };

        std::array<TextClip, MaxRows> m_Names{}, m_Values{};
        std::array<TextClip, FieldCount> m_Fields{};
        std::array<std::uint32_t, MaxRows> m_Handles{};
        std::size_t m_Count{};
        Clip m_Holder{}, m_Main{}, m_Anchor{}, m_Backdrop{}, m_Selector{};
        float m_Bounds[4]{};
        bool m_Title{}, m_Measured{};
        void prepareBackdrop(const blackout::MenuFrame&, const blackout::NativeStage&);
        bool retained(Clip clip) const;
    };
}
