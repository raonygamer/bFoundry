#pragma once
#include "FontSource.hpp"
#include "GlyphBatch.hpp"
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
        static std::unique_ptr<FontAtlas> create(const blackout::GuestGraphicsMemory& memory, const blackout::GuestMaterial& materials, const FontSource& source, const fonts::FontFace& face);

        std::uint32_t address() const
        {
            return m_Address;
        }

        const GlyphBatch& batch() const
        {
            return m_Batch;
        }

        void setSpacing(const blackout::ModAPI& api, const Font& font, bool enabled)
        {
            m_Spacing.setEnabled(api, font, enabled);
        }

    private:
        FontAtlas(const blackout::GuestGraphicsMemory& memory, const FontSource& source) :
            m_Memory(memory),
            m_Spacing(source.TableEnd),
            m_Batch(source.Width, source.Height)
        {
        }

        const blackout::GuestGraphicsMemory& m_Memory;
        LetterSpacing m_Spacing;
        GlyphBatch m_Batch;
        std::uint32_t m_Address{};
        bool m_Registered{};
    };
}
