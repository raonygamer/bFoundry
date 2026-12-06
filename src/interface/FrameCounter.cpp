#include <blackout/interface/FrameCounter.hpp>

#include <blackout/Runner.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>
#include <blackout/interface/HUDLayout.hpp>

#include <blackout/GAllocator.hpp>
#include <blackout/HookGroup.hpp>

#include <brunner/Presentation.hpp>

#include <bjit/Memory.hpp>

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <format>

namespace blackout::interface
{
    namespace
    {
        // The front end's 2D drawing, after Apt's movies, if any, and before it flushes and
        // ends: mov eax, [0x2F3710]; test eax, eax; jbe; call flush; call Draw2D::end.
        constexpr game::CodeSite FlashEnding = { 0x00121ECD, "A1 ? ? ? ? 85 C0 76 05 E8 ? ? ? ? E8" };
        // The font the game's 2D text draws in, which it sets at 0xC0400.
        constexpr game::Address TextFont = { 0x002F433C };
        // A widescreen TV shows the 4:3 frame at 16:9: text drawn this much narrower keeps
        // its shape there.
        constexpr float WideNarrowing = (4.f / 3.f) / (16.f / 9.f);
        // Where the counter stands, and how high its text is, in the 640 by 480 frame.
        constexpr float Left = 8.f;
        constexpr float Top = 8.f;
        constexpr float Size = 11.f;
        constexpr float Ink = 186.f / 255.f;

        std::atomic<bool> s_Shown = { false };
    }

    void FrameCounter::setShown(bool shown) noexcept
    {
        s_Shown = shown;
    }

    bool FrameCounter::shown() noexcept
    {
        return s_Shown;
    }

    bool FrameCounter::install(HookGroup& hooks, const GSymbolTable& symbols)
    {
        constexpr std::array sites = { FlashEnding };
        m_Text = symbols.function<void(GPointer<ui::Font>, GPointer<const std::uint16_t>, float, float, float, GPointer<const float>)>("Draw2D::text");
        if (!m_Presentation || !m_Text || !game::present(game::CodeSearch(*runner().Recompiler), "the frame counter", sites))
        {
            return false;
        }
        hooks.hookInstruction(FlashEnding.Address, [this](bjit::InstructionContext&)
        {
            if (shown())
            {
                draw();
            }
        });
        return true;
    }

    bool FrameCounter::write(std::string_view text) noexcept
    {
        if (text.size() >= std::size(m_Scratch->Text))
        {
            return false;
        }
        for (std::size_t i = 0; i < text.size(); i++)
        {
            m_Scratch->Text[i] = static_cast<unsigned char>(text[i]);
        }
        m_Scratch->Text[text.size()] = 0;
        return true;
    }

    void FrameCounter::draw()
    {
        const auto font = bjit::load<GPointer<ui::Font>>(TextFont);
        const layout::Viewport& viewport = layout::Viewport::current();
        if (!font || viewport.Height == 0)
        {
            return;
        }
        if (!m_Scratch)
        {
            m_Scratch = GAllocator::allocate<Scratch>();
            if (!m_Scratch)
            {
                return;
            }
        }
        // In tenths of a frame a second.
        const auto rate = static_cast<std::int32_t>(std::lround(m_Presentation->framesPerSecond() * 10.0));
        if (rate != m_Shown)
        {
            if (!write(std::format("{}.{}", rate / 10, rate % 10)))
            {
                return;
            }
            m_Shown = rate;
        }
        const layout::Display* const display = layout::Display::current();
        const float narrow = display && display->Wide ? WideNarrowing : 1.f;
        const float unit = static_cast<float>(viewport.Height) / 480.f;
        // Narrower glyphs as well as a narrower place, for the text's own width.
        const float scale = font->ScaleX;
        font->ScaleX = scale * narrow;
        const GPointer<const std::uint16_t> text = GPointer<const std::uint16_t>(m_Scratch.address() + offsetof(Scratch, Text));
        const GPointer<const float> colour = GPointer<const float>(m_Scratch.address() + offsetof(Scratch, Colour));
        // A shadow, a pixel down and right, then the text.
        for (const float shift : { 1.f, 0.f })
        {
            const float ink = shift != 0.f ? 0.f : Ink;
            m_Scratch->Colour[0] = m_Scratch->Colour[1] = m_Scratch->Colour[2] = ink;
            m_Scratch->Colour[3] = 1.f;
            m_Text(font, text, (Left + shift) * unit * narrow, (Top + shift) * unit, Size * unit, colour);
        }
        font->ScaleX = scale;
    }
}
