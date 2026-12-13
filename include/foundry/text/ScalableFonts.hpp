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

        // fontFolder keeps the rebuilt faces; display outlives it.
        ScalableFonts(bjit::guest::Machine& machine, runner::Presentation& display, std::filesystem::path fontFolder);
        ~ScalableFonts();
        ScalableFonts(const ScalableFonts&) = delete;
        ScalableFonts& operator=(const ScalableFonts&) = delete;

        // Whether the game's code is as the fonts' hook expects.
        bool IsAvailable() const noexcept
        {
            return available;
        }

        bool IsEnabled() const noexcept
        {
            return enabled;
        }

        std::int32_t GetAAStrength() const noexcept
        {
            return aaStrength;
        }

        std::int32_t GetSharpness() const noexcept
        {
            return sharpness;
        }

        bool HasGlyphSpacing() const noexcept
        {
            return glyphSpacing;
        }

        // Each from the next batch the game draws on.
        void SetEnabled(bool on) noexcept;
        // In percent, in steps of PercentStep up to MostAAStrength or MostSharpness.
        void SetAAStrength(std::int32_t percent) noexcept;
        void SetSharpness(std::int32_t percent) noexcept;
        void SetGlyphSpacing(bool spacing) noexcept;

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
        void Flush(const std::function<void()>& original);
        // Takes in font changes, the worker's results and the settings.
        void Tick();
        void Prepare();
        void Detach(std::size_t index);
        void ApplyParameters(const Active& slot);
        void ApplySpacing(Active& slot, bool spacing);

        runner::Presentation& presentation;
        std::filesystem::path folder;
        bool available = false;
        bool enabled = true;
        std::int32_t aaStrength = DefaultAAStrength;
        std::int32_t sharpness = DefaultSharpness;
        bool glyphSpacing = true;
        bool parametersChanged = false;
        std::array<SourceID, 2> observed = {};
        std::array<std::shared_ptr<FontSource>, 2> sources;
        std::array<std::shared_ptr<FontSource>, 2> requested;
        // The coverage scale the interface's size asks for, and the one last prepared.
        std::uint32_t scale = 2;
        std::uint32_t requestedScale = 0;
        std::array<Active, 2> active;
        // The faces built so far, by the worker only while it runs.
        std::array<std::shared_ptr<FontSource>, 2> faceSources;
        std::array<std::shared_ptr<FontFace>, 2> faces;
        std::future<PreparedFonts> work;
        // Last, so that its hook goes first.
        hooks::OwnedHookGroup hooks;
    };
}
