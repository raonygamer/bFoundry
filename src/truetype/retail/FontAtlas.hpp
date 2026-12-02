#pragma once
#include "FontSource.hpp"
#include "core/game/GameFonts.hpp"
#include "truetype/fonts/FontEngine.hpp"
#include <blackout/GPointer.hpp>
#include <blackout/GuestGraphicsMemory.hpp>
#include <blackout/GuestMaterial.hpp>

namespace retail
{
    class FontAtlas
    {
    public:
        FontAtlas(const FontAtlas&) = delete;
        ~FontAtlas();
        static std::unique_ptr<FontAtlas> create(const blackout::GuestGraphicsMemory& memory, const blackout::GuestMaterial& materials, const FontSource& source, const fonts::FontFace& face, FontOrigin origin);

        std::uint32_t address() const
        {
            return m_Address;
        }

        void setSpacing(const blackout::ModAPI& api, const Font& font, bool enabled)
        {
            m_Spacing.setEnabled(api, font, enabled);
        }

    private:
        FontAtlas(const blackout::GuestGraphicsMemory& memory, blackout::GPointer<Glyph> tableEnd) :
            m_Memory(memory),
            m_Spacing(tableEnd)
        {
        }

        const blackout::GuestGraphicsMemory& m_Memory;
        LetterSpacing m_Spacing;
        std::uint32_t m_Address{};
        bool m_Registered{};
    };
}
