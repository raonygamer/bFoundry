#pragma once

#include <foundry/Export.hpp>

#include <foundry/hooks/OwnedHookGroup.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <future>
#include <memory>

namespace bjit::guest
{
    class Machine;
}

namespace runner
{
    class Presentation;
}

namespace foundry
{
}

namespace foundry::text
{
    class FontAtlas;
    class FontFace;
    struct FontSource;

    // SCALABLE FONTS: the game's two bitmap fonts drawn from outlines at any resolution. As
    // the game loads a font, its glyphs are traced into outlines and built into a TrueType
    // face on a worker, kept in a folder for the next runs; the outlines are then attached
    // to the font's bitmap as a material, which bRunner draws each glyph's pixels through,
    // and the 2D batch's glyph quads are widened for their edges. Artwork keeps its pixels.
    // The glyphs' coverage is cached at a scale the interface's height sets, and rebuilt on
    // the worker as it crosses a power of two, the last kept until the new is ready.
    // AA STRENGTH and SHARPNESS STRENGTH set the material's parameters; GLYPH SPACING
    // rewrites the letters' side bearings in the game's glyph tables. On the title's thread.
    class FOUNDRY_API ScalableFonts
    {
    public:
        static constexpr std::int32_t PercentStep = 25;
        static constexpr std::int32_t MostAAStrength = 200;
        static constexpr std::int32_t MostSharpness = 100;
        static constexpr std::int32_t DefaultAAStrength = 150;
        static constexpr std::int32_t DefaultSharpness = 100;

        // folder keeps the rebuilt faces; presentation outlives it.
        ScalableFonts(bjit::guest::Machine& recompiler, runner::Presentation& presentation, std::filesystem::path folder);
        ~ScalableFonts();
        ScalableFonts(const ScalableFonts&) = delete;
        ScalableFonts& operator=(const ScalableFonts&) = delete;

        // Whether the game's code is as the fonts' hook expects.
        bool available() const noexcept
        {
            return m_Available;
        }

        bool enabled() const noexcept
        {
            return m_Enabled;
        }

        std::int32_t aaStrength() const noexcept
        {
            return m_AAStrength;
        }

        std::int32_t sharpness() const noexcept
        {
            return m_Sharpness;
        }

        bool glyphSpacing() const noexcept
        {
            return m_GlyphSpacing;
        }

        // Each from the next batch the game draws on.
        void setEnabled(bool enabled) noexcept;
        // In percent, in steps of PercentStep up to MostAAStrength or MostSharpness.
        void setAAStrength(std::int32_t percent) noexcept;
        void setSharpness(std::int32_t percent) noexcept;
        void setGlyphSpacing(bool spacing) noexcept;

    private:
        // What the game's font objects and bitmaps are, to tell when they change.
        struct SourceID
        {
            bjit::guest::Address Object = 0;
            bjit::guest::Address Material = 0;
            bjit::guest::Address Texels = 0;
            std::uint32_t Format = 0;
            bjit::guest::Address TableEnd = 0;

            bool operator==(const SourceID&) const = default;
        };

        struct Prepared
        {
            std::shared_ptr<FontSource> Source;
            std::unique_ptr<FontAtlas> Atlas;
            // The coverage scale asked for.
            std::uint32_t Scale = 0;
        };

        using PreparedFonts = std::array<Prepared, 2>;

        // A font in use: its atlas, the coverage scale asked of it, and its material's
        // number once attached.
        struct Active
        {
            std::shared_ptr<FontSource> Source;
            std::unique_ptr<FontAtlas> Atlas;
            std::uint32_t Scale = 0;
            std::uint32_t Material = 0;
        };

        // The 2D batch's flush: ticks, then widens the glyph quads of an outlined font.
        void flush(const std::function<void()>& original);
        // Takes in font changes, the worker's results and the settings.
        void tick();
        void prepare();
        void detach(std::size_t index);
        void applyParameters(const Active& active);
        void applySpacing(Active& active, bool spacing);

        runner::Presentation& m_Presentation;
        std::filesystem::path m_Folder;
        bool m_Available = false;
        bool m_Enabled = true;
        std::int32_t m_AAStrength = DefaultAAStrength;
        std::int32_t m_Sharpness = DefaultSharpness;
        bool m_GlyphSpacing = true;
        bool m_ParametersChanged = false;
        // The texture bound to the device's first stage.
        bjit::guest::Address m_Bound = 0;
        std::array<SourceID, 2> m_Observed = {};
        std::array<std::shared_ptr<FontSource>, 2> m_Sources;
        std::array<std::shared_ptr<FontSource>, 2> m_Requested;
        // The coverage scale the interface's size asks for, and the one last prepared.
        std::uint32_t m_Scale = 2;
        std::uint32_t m_RequestedScale = 0;
        std::array<Active, 2> m_Active;
        // The faces built so far, by the worker only while it runs.
        std::array<std::shared_ptr<FontSource>, 2> m_FaceSources;
        std::array<std::shared_ptr<FontFace>, 2> m_Faces;
        std::future<PreparedFonts> m_Work;
        // Last, so that its hook goes first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
