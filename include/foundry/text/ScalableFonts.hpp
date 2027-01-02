#pragma once

#include <foundry/Export.hpp>
#include <foundry/display/CanvasFilters.hpp>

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

namespace foundry::host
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

    /// Reconstructs the game's two bitmap fonts as cached TrueType faces and attaches outline materials to their
    /// textures. Glyph quads widen for edge coverage while artwork keeps its pixels. Changes to UI height request
    /// new power-of-two coverage scales, keeping the last atlas during preparation.
    ///
    /// @note Update hooks and options on the title thread. Only the worker reconstructs faces and coverage. AA
    ///       STRENGTH and SHARPNESS STRENGTH affect the material, while GLYPH SPACING changes the game's glyph
    ///       table.
    class FOUNDRY_API ScalableFonts
    {
    public:
        /// Menu adjustment in percentage points for both material controls.
        static constexpr std::int32_t PercentStep = 25;
        static constexpr std::int32_t MostAAStrength = 200;    ///< Largest antialiasing percentage.
        static constexpr std::int32_t MostSharpness = 100;     ///< Largest sharpening percentage.
        static constexpr std::int32_t DefaultAAStrength = 150; ///< Initial footprint setting in percent.
        static constexpr std::int32_t DefaultSharpness = 100;  ///< Initial coverage sharpening in percent.

        /// Installs the batch hook where the title's drawing code matches.
        ///
        /// @param machine Machine whose hook manager outlives this object.
        /// @param display Presentation service retained through teardown.
        /// @param registry Recorder-owned canvas materials.
        /// @param program Glyph sampling shader retained by the registry.
        /// @param fontFolder Cache directory for reconstructed faces.
        ScalableFonts(bjit::guest::Machine& machine, foundry::host::Presentation& display, display::CanvasFilters& registry, host::render::ShaderHandle program, std::filesystem::path fontFolder);
        /// Waits for the worker and detaches all active materials and spacing.
        ~ScalableFonts();
        /// Keeps hooks and worker references bound to a single owner.
        ScalableFonts(const ScalableFonts&) = delete;
        /// Keeps hooks and worker references bound to a single owner.
        ScalableFonts& operator=(const ScalableFonts&) = delete;

        /// Checks hook installation.
        ///
        /// @return True if the expected batch code was found and intercepted.
        bool IsAvailable() const noexcept
        {
            return available;
        }

        /// Reads the requested font mode.
        ///
        /// @return True if the next batch should use available outline materials.
        bool IsEnabled() const noexcept
        {
            return enabled;
        }

        /// Reads the selected antialiasing setting.
        ///
        /// @return Stepped percentage controlling the integration footprint.
        std::int32_t GetAAStrength() const noexcept
        {
            return aaStrength;
        }

        /// Reads the selected sharpening setting.
        ///
        /// @return Percentage of smooth-step shaping applied to coverage.
        std::int32_t GetSharpness() const noexcept
        {
            return sharpness;
        }

        /// Checks the optical spacing preference.
        ///
        /// @return True if adjusted metrics are requested while scalable fonts are enabled.
        bool HasGlyphSpacing() const noexcept
        {
            return glyphSpacing;
        }

        /// Changes the rendering mode from the next batch.
        ///
        /// @param on Whether to attach outline materials where available.
        void SetEnabled(bool on) noexcept;
        /// Updates the antialiasing footprint for the next batch.
        ///
        /// @param percent Percentage clamped to MostAAStrength and rounded to PercentStep.
        void SetAAStrength(std::int32_t percent) noexcept;
        /// Updates coverage shaping for the next batch.
        ///
        /// @param percent Percentage clamped to MostSharpness and rounded to PercentStep.
        void SetSharpness(std::int32_t percent) noexcept;
        /// Changes spacing for the next batch.
        ///
        /// @param spacing True to use optical bearings while enabled.
        void SetGlyphSpacing(bool spacing) noexcept;

    private:
        /// What the game's font objects and bitmaps are, to tell when they change.
        struct SourceID
        {
            bjit::guest::Address Object = 0;   ///< Guest font object address.
            bjit::guest::Address Material = 0; ///< Guest texture object address.
            bjit::guest::Address Texels = 0;   ///< Texture data address used to attach a material.
            std::uint32_t Format = 0;          ///< Texture format word including the bitmap dimensions.
            bjit::guest::Address TableEnd = 0; ///< Glyph table boundary used to detect a reload.

            /// Compares the captured object, texture and glyph table identities.
            ///
            /// @return True when all tracked source fields match.
            bool operator==(const SourceID&) const = default;
        };

        /// One worker result awaiting adoption on the title thread.
        struct Prepared
        {
            std::shared_ptr<FontSource> Source; ///< Snapshot used to reject a result for a replaced font.
            std::unique_ptr<FontAtlas> Atlas;   ///< Prepared coverage data or null on reconstruction failure.
            /// The coverage scale asked for.
            std::uint32_t Scale = 0;
        };

        /// Paired worker results in big and small font order.
        using PreparedFonts = std::array<Prepared, 2>;

        /// A font in use: its atlas, the coverage scale asked of it, and its material's number once attached.
        struct Active
        {
            std::shared_ptr<FontSource> Source; ///< Bitmap snapshot kept alive by the active slot.
            std::shared_ptr<FontAtlas> Atlas;   ///< Packed curves, coverage and spacing adjustments.
            std::uint32_t Scale = 0;            ///< Requested scale, even when the atlas fit only a lower one.
            std::uint32_t Material = 0;         ///< Presentation attachment identifier, zero if detached.
        };

        /// Refreshes the active fonts and widens matching quads before calling the original flush.
        ///
        /// @note BLACK reuses the last two vertices of a full strip as seeds for the next batch. Restore those
        ///       vertices after drawing.
        /// @param original Continuation invoking the unmodified batch submission.
        void Flush(const std::function<void()>& original);
        /// Observes changed font identities, adopts finished work and applies settings without waiting for the
        /// worker.
        void Tick();
        /// Starts reconstruction for changed sources and scales.
        ///
        /// @note Called only without an active worker. BLACK keeps the large font first, allowing the small face
        ///       to reuse its symbols.
        void Prepare();
        /// Restores spacing where the table still matches and releases the material.
        ///
        /// @param index Index of the big or small font slot.
        void Detach(std::size_t index);
        /// Sends footprint and sharpening values for an attached material.
        ///
        /// @param slot Current font slot, ignored when detached.
        void ApplyParameters(const Active& slot);
        /// Adjusts the glyph table corresponding to an active atlas.
        ///
        /// @param slot Active slot with an atlas.
        /// @param spacing Whether to install or restore the adjusted bearings.
        void ApplySpacing(Active& slot, bool spacing);

        foundry::host::Presentation& presentation;            ///< Reports the fitted picture size.
        display::CanvasFilters& filters;                      ///< Canvas image registrations.
        host::render::ShaderHandle shader;                    ///< Static coverage program.
        std::filesystem::path folder;                         ///< Cache directory for reconstructed TrueType files.
        bool available = false;                               ///< Whether the batch hook was installed.
        bool enabled = true;                                  ///< User request for scalable rendering.
        std::int32_t aaStrength = DefaultAAStrength;          ///< Requested antialiasing percentage.
        std::int32_t sharpness = DefaultSharpness;            ///< Requested coverage sharpening percentage.
        bool glyphSpacing = true;                             ///< Whether to adjust side bearings with the material active.
        bool parametersChanged = false;                       ///< Whether attached materials need fresh settings.
        std::array<SourceID, 2> observed = {};                ///< Last observed guest identities for each font slot.
        std::array<std::shared_ptr<FontSource>, 2> sources;   ///< Captured inputs corresponding to the current identities.
        std::array<std::shared_ptr<FontSource>, 2> requested; ///< Snapshots used for the last preparation request.
        /// Current UI height's preferred coverage factor.
        std::uint32_t scale = 2;
        std::uint32_t requestedScale = 0; ///< Coverage factor last requested of the worker.
        std::array<Active, 2> active;     ///< Slots managed on the title thread.
        /// Bitmap inputs matching the worker's reusable faces.
        std::array<std::shared_ptr<FontSource>, 2> faceSources;
        std::array<std::shared_ptr<FontFace>, 2> faces; ///< Scalable faces reused across changes in coverage density.
        std::future<PreparedFonts> work;                ///< At most one outstanding pair of worker results.
        /// Last, so that its hook goes first.
        hooks::OwnedHookGroup hooks;
    };
}
