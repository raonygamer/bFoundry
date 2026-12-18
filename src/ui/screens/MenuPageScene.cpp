#include <foundry/ui/screens/MenuPageScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/Navigation.hpp>
#include <foundry/ui/scene/blueprints/ButtonPromptBlueprint.hpp>
#include <foundry/ui/scene/components/ButtonGlyph.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/MenuEvents.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <ranges>
#include <span>
#include <tuple>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        /// Presses dispatched by the active front end.
        using black::MenuInput;
        using namespace scene;

        /// Horizontal offset to a left-aligned label's first glyph.
        ///
        /// @note BLACK's Main places the open page by hand at frame 29 and TextAnim at its last frame. Align the
        ///       column at the prompts' glyphs and indent the rows to the prompts' labels. Apt adds two units
        ///       inside FieldInset, four in all.
        constexpr float FieldTextLeft = FieldInset.X + 2.f;
        /// Stage margin above the logo.
        constexpr float PageTop = 36.f;
        constexpr float PageBottom = 12.f; ///< Stage margin below the footer.

        /// Source of the shared menu logo.
        ///
        /// @note Common.bin's g_BLACK_Logo maps image 21 (BLACK_Logo.tif) across a 256 by 32 shape at half
        ///       intensity. Main draws it at 0.75 scale, slightly inside the column. Core's half-size logo at 1.5
        ///       scale gives the same result.
        /// @return Preferred high-resolution title texture or the shared mission texture using the same UVs.
        bjit::guest::Address LogoTexture()
        {
            const auto common = TexturePage("common", 0);
            return common ? common : TexturePage("core", 0);
        }

        /// Native dimensions of the shared logo.
        constexpr Point LogoSize = { 256.f, 32.f };
        constexpr float LogoScale = 0.75f; ///< Scale from the common movie to the menu.
        /// Top eighth of common's image 21 or core's image 4, both named BLACK_Logo.tif.
        constexpr Rect LogoUV = { 0.f, 0.f, 1.f, 0.125f };
        constexpr float LogoLeft = 6.3f;    ///< Inset from the column to the logo's left edge.
        constexpr float LogoLetters = 20.f; ///< Horizontal inset to the first lettering in the source image.

        /// Vertical separation for the first button beneath the logo.
        ///
        /// @note The movie places left-aligned fields 25 units apart with size 15 text in ARGB 0xFF6F917C, four
        ///       units inside the bounds.
        constexpr float RowsBelowLogo = 67.f;
        /// Heading size in stage units.
        ///
        /// @note In confirmwarning, &FE_CONFIRMTITLE uses the first font at 30 below the logo and
        ///       &FE_CONFIRMMESSAGE uses 15. Both wrap in white inside FieldInset. The scene ends the title field
        ///       at the message instead of overlapping their bounds.
        constexpr float TitleSize = 30.f;
        constexpr float BodySize = 15.f; ///< Message font size.
        /// Message area down to the first row.
        constexpr Point MessageField = { 299.f, 86.8f };
        constexpr float RowSize = 15.f; ///< Menu button font size.

        /// Vertical spacing of the footer prompts.
        ///
        /// @note Corexbox's Control_Prompt_SELECT_Ver and Control_Prompt_CONFIRM show $FE_SELECT and $FE_CONFIRM
        ///       in white at 15, spaced 28 apart. The scene packs larger glyphs closer with a 20-unit slot and a
        ///       four-unit gap.
        constexpr float PromptPitch = 22.f;
        constexpr float ShortcutIndent = 110.f; ///< Movie offset from Back to the extra options commands.
        constexpr float PromptGap = 8.f;        ///< Minimum gap for languages with wide confirmation labels.
        constexpr float PromptSize = 15.f;      ///< Label size shared by the footer prompts.

        /// Origin of the row highlight at the left midpoint.
        ///
        /// @note BkMenuButton's movieClip scales to 1.1 and turns white on frames 1 through 10 by multiplying by
        ///       1 minus progress and adding progress times 254. Frames 11 through 19 reverse it.
        constexpr Point HighlightPivot = { 0.f, 0.5f };
        /// Zero-based stop at HighlightFrame, the tenth of nineteen frames.
        constexpr float HighlightFrame = 9.f;
        constexpr float ClipFrames = 19.f;            ///< Length of a complete highlight and return.
        constexpr float HighlightScale = 0.1f;        ///< Extra scale at full highlight.
        constexpr float HighlightAdd = 254.f / 255.f; ///< Maximum normalized RGB offset before Apt shading.

        /// Open selector dimensions.
        ///
        /// @note Main's LockSelectorPos puts common's Button_Selector_Animation on the focused row. Its 250 by 26
        ///       box has two-unit bars and lines reaching from the rail's back to the screen edge.
        constexpr Point SelectorBox = { 250.f, 26.f };
        constexpr float ValueGap = 10.f;       ///< Minimum gap between a label and its value.
        constexpr float DisabledAlpha = 0.45f; ///< Opacity of unavailable controls and prompts.
        constexpr float ScrollSpeed = 25.f;    ///< Long captions roll by this many menu units per second.
        constexpr float ScrollPause = 1.f;     ///< Time to read the start and end of an overflowing field.

        constexpr float SelectorBarWidth = 2.f; ///< Thickness of the vertical selector strokes.
        constexpr float SelectorInset = 5.f;    ///< How far the centred selector box extends left of the row.

        /// Keeps the selector and flash within closely spaced rows.
        ///
        /// @param pitch Distance between row origins.
        /// @return Smaller of the authored height and row pitch.
        constexpr float SelectorHeight(float pitch) noexcept
        {
            return std::min(SelectorBox.Y, pitch);
        }

        /// Centres the selector vertically in its row.
        ///
        /// @param pitch Distance between row origins.
        /// @return Space above and below the box.
        constexpr float SelectorOver(float pitch) noexcept
        {
            return (pitch - SelectorHeight(pitch)) / 2.f;
        }

        /// Allowance for first-row highlight growth above the clip.
        ///
        /// A row's height separates the visible list from the footer.
        constexpr float ViewAbove = 2.f;

        /// Frames between consecutive reveals.
        ///
        /// @note TextAnim starts on the page's first frame and continues past Main's stop at 29. The title menus'
        ///       ch17 and options' ch25 both flash a white box over each selector position for ten frames.
        constexpr float RowsShownApart = 3.f;
        /// Frame-by-frame row flicker and fade ending fully transparent.
        constexpr std::array<float, 10> StripOpacity = { 1.f, 0x4C / 255.f, 1.f, 0x4C / 255.f, 1.f, 1.f, 0xBF / 255.f, 0x7F / 255.f, 0x3F / 255.f, 0.f };

        /// Dimensions of the horizontal marker, swapped for the vertical stroke.
        ///
        /// @note TextAnim keys white 10 by 2 and 2 by 10 dashes once per frame. MenuSweepAxis maps their progress
        ///       to the laid-out bounds with each inner edge touching the box.
        constexpr Point MarkerAcross = { 10.f, 2.f };
        /// Four frames of flicker followed by disappearance.
        constexpr std::array<float, 5> MarkersFlicker = { 0x4C / 255.f, 1.f, 0x4C / 255.f, 1.f, 0.f };
        /// Title menu sweep from the right across the top and down the left.
        constexpr std::array<Point, 35> TopMarkerPath = { { { 257.f, 0.f }, { 256.45f, 0.f }, { 254.85f, 0.f }, { 252.2f, 0.f }, { 248.5f, 0.f }, { 243.75f, 0.f }, { 237.9f, 0.f }, { 231.f, 0.f }, { 223.f, 0.f }, { 214.f, 0.f }, { 203.9f, 0.f }, { 192.75f, 0.f }, { 180.55f, 0.f }, { 167.25f, 0.f }, { 152.9f, 0.f }, { 137.5f, 0.f }, { 121.05f, 0.f }, { 103.55f, 0.f }, { 84.95f, 0.f }, { 65.3f, 0.f }, { 44.6f, 0.f }, { 22.85f, 0.f }, { 0.f, 0.f }, { 0.f, 0.0068f }, { 0.f, 0.0263f }, { 0.f, 0.0598f }, { 0.f, 0.106f }, { 0.f, 0.1654f }, { 0.f, 0.2383f }, { 0.f, 0.3244f }, { 0.f, 0.4236f }, { 0.f, 0.536f }, { 0.f, 0.662f }, { 0.f, 0.8011f }, { 0.f, 0.9533f } } };
        /// Title menu sweep down the right and back along the bottom.
        constexpr std::array<Point, 35> RightMarkerPath = { { { 261.2f, 0.0467f }, { 261.2f, 0.0506f }, { 261.2f, 0.0618f }, { 261.2f, 0.0803f }, { 261.2f, 0.1065f }, { 261.2f, 0.1396f }, { 261.2f, 0.1809f }, { 261.2f, 0.2291f }, { 261.2f, 0.285f }, { 261.2f, 0.3482f }, { 261.2f, 0.4193f }, { 261.2f, 0.4971f }, { 261.2f, 0.5832f }, { 261.2f, 0.6761f }, { 261.2f, 0.7768f }, { 261.2f, 0.8847f }, { 261.2f, 1.f }, { 260.4f, 1.f }, { 258.05f, 1.f }, { 254.1f, 1.f }, { 248.55f, 1.f }, { 241.45f, 1.f }, { 232.75f, 1.f }, { 222.5f, 1.f }, { 210.65f, 1.f }, { 197.2f, 1.f }, { 182.2f, 1.f }, { 165.6f, 1.f }, { 147.4f, 1.f }, { 127.65f, 1.f }, { 106.35f, 1.f }, { 83.4f, 1.f }, { 58.95f, 1.f }, { 32.85f, 1.f }, { 5.2f, 1.f } } };

        /// Sweep under the title and down the left.
        ///
        /// @note Optionsmenuxbox keys the markers at depths 37 and 39 on frames 4 through 62. Both trace the
        ///       title and rows between their combined extremes. The first goes right and back before descending.
        constexpr std::array<Point, 59> OptionsTopMarkerPath = { { { -12.2f, -118.6f }, { -11.6f, -118.6f }, { -9.6f, -118.6f }, { -6.3f, -118.6f }, { -1.7f, -118.6f }, { 4.2f, -118.6f }, { 11.5f, -118.6f }, { 20.1f, -118.6f }, { 30.f, -118.6f }, { 41.2f, -118.6f }, { 53.8f, -118.6f }, { 67.6f, -118.6f }, { 82.8f, -118.6f }, { 99.3f, -118.6f }, { 117.1f, -118.6f }, { 136.2f, -118.6f }, { 156.7f, -118.6f }, { 178.5f, -118.6f }, { 201.6f, -118.6f }, { 226.f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 217.9f, -118.6f }, { 186.1f, -118.6f }, { 156.6f, -118.6f }, { 129.2f, -118.6f }, { 104.1f, -118.6f }, { 81.2f, -118.6f }, { 60.3f, -118.6f }, { 41.8f, -118.6f }, { 25.4f, -118.6f }, { 11.1f, -118.6f }, { -0.9f, -118.6f }, { -10.8f, -118.6f }, { -18.4f, -118.6f }, { -23.9f, -118.6f }, { -27.1f, -118.6f }, { -28.2f, -118.6f }, { -28.2f, -117.8f }, { -28.2f, -115.2f }, { -28.2f, -110.9f }, { -28.2f, -104.9f }, { -28.2f, -97.2f }, { -28.2f, -87.8f }, { -28.2f, -76.7f }, { -28.1f, -63.9f }, { -28.1f, -49.3f }, { -28.1f, -33.1f }, { -28.1f, -15.1f }, { -28.f, 4.6f }, { -28.f, 25.9f }, { -28.f, 49.f } } };
        /// Second options stroke, rising up the left, crossing the title and returning along the right and
        /// bottom.
        constexpr std::array<Point, 59> OptionsRightMarkerPath = { { { -20.9f, -128.1f }, { -20.8f, -130.6f }, { -20.5f, -138.1f }, { -20.2f, -150.8f }, { -19.7f, -168.2f }, { -2.2f, -168.2f }, { 15.1f, -168.2f }, { 32.6f, -168.2f }, { 50.f, -168.2f }, { 67.4f, -168.2f }, { 84.8f, -168.2f }, { 102.3f, -168.2f }, { 119.8f, -168.1f }, { 137.1f, -168.1f }, { 154.6f, -168.1f }, { 172.f, -168.1f }, { 189.4f, -168.1f }, { 206.9f, -168.1f }, { 224.3f, -168.1f }, { 241.7f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -166.8f }, { 259.1f, -162.8f }, { 259.1f, -156.1f }, { 259.1f, -146.8f }, { 259.1f, -134.8f }, { 259.1f, -120.1f }, { 259.1f, -102.8f }, { 259.1f, -82.7f }, { 259.1f, -60.f }, { 259.1f, -34.7f }, { 259.1f, -6.7f }, { 259.1f, 24.f }, { 259.1f, 57.5f }, { 258.2f, 57.5f }, { 255.4f, 57.5f }, { 250.6f, 57.5f }, { 243.9f, 57.5f }, { 235.2f, 57.5f }, { 224.8f, 57.5f }, { 212.4f, 57.5f }, { 198.f, 57.5f }, { 181.8f, 57.6f }, { 163.6f, 57.7f }, { 143.6f, 57.7f }, { 121.6f, 57.7f }, { 97.7f, 57.8f }, { 71.8f, 57.8f }, { 44.2f, 57.9f }, { 14.6f, 58.f }, { -17.f, 58.f } } };

        /// Timing and paired marker paths for one TextAnim reveal.
        struct TextAnimTimeline
        {
            float Frames;       ///< Duration of the independent text reveal timeline.
            float RowsShownAt;  ///< Frame when the first row appears.
            float TitleShownAt; ///< Start of the title reveal and flash.
            float MarkersFrom;  ///< First frame of marker motion.
            /// Equal-length paths for the two strokes.
            std::array<std::span<const Point>, 2> Markers;
            bool SharedExtremes; ///< Whether both paths map from a common bounding box.
        };

        /// Row-only timeline.
        ///
        /// @note Blacktitlemenu ch15 uses depths 13 and 15 to trace the rows from frame 23, with no title.
        constexpr TextAnimTimeline TitleMenuText = { 95.f, 43.f, 0.f, 23.f, { TopMarkerPath, RightMarkerPath }, false };
        /// Timeline for the heading flash followed by the setup rows.
        constexpr TextAnimTimeline OptionsText = { 99.f, 46.f, 11.f, 4.f, { OptionsTopMarkerPath, OptionsRightMarkerPath }, true };

        /// OperatorProfile TextAnim (61) reveals rank on frame 43 and the remaining lines from 49.
        constexpr TextAnimTimeline StatisticsText = { 100.f, 43.f, 11.f, 4.f, { OptionsTopMarkerPath, OptionsRightMarkerPath }, true };
        /// Difficulty TextAnim (31) starts the first row on frame 44 and the description on frame 56.
        constexpr TextAnimTimeline DifficultyText = { 85.f, 44.f, 11.f, 0.f, { OptionsTopMarkerPath, OptionsRightMarkerPath }, true };

        const TextAnimTimeline* Timeline(MenuTextAnim anim) noexcept;

        /// Looks up the independent text duration.
        ///
        /// @param anim Reveal sequence selected by the page.
        /// @return Number of frames, zero without TextAnim.
        float TextFrames(MenuTextAnim anim) noexcept
        {
            const TextAnimTimeline* const text = Timeline(anim);
            if (anim == MenuTextAnim::Report)
            {
                // ResultsScreen reveals mission time at frame 375, then finishes its flash.
                return 400.f;
            }
            return text ? text->Frames : 0.f;
        }

        /// Resolves the page's reveal sequence.
        ///
        /// @param anim Sequence selected by the page.
        /// @return Static timeline or null for immediate display.
        const TextAnimTimeline* Timeline(MenuTextAnim anim) noexcept
        {
            switch (anim)
            {
            case MenuTextAnim::TitleMenu:
                return &TitleMenuText;
            case MenuTextAnim::Options:
                return &OptionsText;
            case MenuTextAnim::Statistics:
                return &StatisticsText;
            case MenuTextAnim::Difficulty:
                return &DifficultyText;
            default:
                return nullptr;
            }
        }

        /// Length of the title flash.
        ///
        /// @note Options TextAnim places ch24 over the heading. Its white ch23 box (300 by 32) fades in on frames
        ///       6 through 10, blinks off, on and off, then fades out by frame 20.
        constexpr float TitleFlashFrames = 21.f;
        constexpr float TitleFlashHeight = 32.f; ///< Height of the heading overlay in stage units.
        /// The box reaches this far above the title's text.
        constexpr float TitleFlashOver = 5.f;
        constexpr float FlashSquareWidth = 8.f; ///< Unscaled width of common's Square stretched to the box height.
        /// Held alpha keys for the white title backdrop.
        constexpr std::array<float, 21> FlashBoxOpacity = { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0x0E / 255.f, 0x3D / 255.f, 0x89 / 255.f, 0xF5 / 255.f, 0.f, 1.f, 0.f, 0xB2 / 255.f, 0x94 / 255.f, 0x76 / 255.f, 0x59 / 255.f, 0x3B / 255.f, 0x1D / 255.f, 0.f };

        /// A travelling square in a heading flash.
        struct FlashSquare
        {
            float Start;   ///< Initial centre measured from the leading edge of the wipe.
            float Opacity; ///< Alpha held until the stroke disappears.
        };

        /// @note Options ch24 and ResultsScreen ch48 add a square each frame. Each placement
        ///       sets its alpha once. Subsequent keys move and stretch it without changing that alpha.
        constexpr FlashSquare FlashSquares[] = {
            { 1.9f, 1.f }, { 7.9f, 0xB2 / 255.f }, { 21.9f, 0x7F / 255.f }, { 32.9f, 0x4C / 255.f }, { 42.9f, 0x19 / 255.f }
        };

        /// Samples a step sequence without interpolation.
        ///
        /// @tparam Extent Positive number of keys.
        /// @param keys One value per movie frame.
        /// @param frame Fractional frame to sample.
        /// @return Current key clamped to the first or last at the ends.
        template <std::size_t Extent>
        float HeldAt(const std::array<float, Extent>& keys, float frame) noexcept
        {
            return keys[std::min(static_cast<std::size_t>(std::max(frame, 0.f)), Extent - 1)];
        }

        /// Held placements on Main's timeline.
        ///
        /// @note The left ruler at depth 1 is FEMain's Rolling number& bar or InGameOn's Ruler_Line1. Together
        ///       with ruler_ line 2 it enters from the right by frame 11, holds to 20, parts by 29 and exits
        ///       right by 39. At rest the inward rail edges frame the film, curtains outside. Motion is relative
        ///       to these resting points at Main's heights.
        struct RulerKey
        {
            std::uint16_t Frame; ///< First Main frame to use this placement.
            Point RollingBar,    ///< Origin of the left ruler.
                Line;            ///< Origin of ruler_ line 2 on the right.
        };

        /// FEMain title page ruler placements.
        constexpr std::array<RulerKey, 31> FrontEndRulerKeys = { {
            { 0, { 784.2f, 245.35f }, { 726.35f, 229.45f } },
            { 1, { 677.7f, 245.35f }, { 627.6f, 229.2f } },
            { 2, { 581.35f, 245.35f }, { 538.25f, 228.95f } },
            { 3, { 495.15f, 245.4f }, { 458.3f, 228.75f } },
            { 4, { 419.1f, 245.35f }, { 387.8f, 228.55f } },
            { 5, { 353.15f, 245.35f }, { 326.65f, 228.4f } },
            { 6, { 297.35f, 245.35f }, { 274.9f, 228.25f } },
            { 7, { 251.75f, 245.35f }, { 232.6f, 228.15f } },
            { 8, { 216.25f, 245.35f }, { 199.65f, 228.05f } },
            { 9, { 190.9f, 245.35f }, { 176.15f, 228.f } },
            { 10, { 175.65f, 245.35f }, { 162.05f, 227.95f } },
            { 11, { 170.6f, 245.3f }, { 157.3f, 227.95f } },
            { 21, { 160.1f, 245.3f }, { 169.9f, 227.95f } },
            { 22, { 150.85f, 245.3f }, { 181.f, 227.95f } },
            { 23, { 142.8f, 245.3f }, { 190.65f, 227.95f } },
            { 24, { 136.05f, 245.3f }, { 198.8f, 227.95f } },
            { 25, { 130.5f, 245.3f }, { 205.45f, 227.95f } },
            { 26, { 126.15f, 245.3f }, { 210.65f, 227.95f } },
            { 27, { 123.05f, 245.3f }, { 214.35f, 227.95f } },
            { 28, { 121.2f, 245.3f }, { 216.55f, 227.95f } },
            { 29, { 120.6f, 245.3f }, { 217.3f, 227.95f } },
            { 30, { 246.7f, 245.5f }, { 314.3f, 227.95f } },
            { 31, { 359.5f, 245.65f }, { 401.1f, 227.95f } },
            { 32, { 459.05f, 245.8f }, { 477.7f, 228.f } },
            { 33, { 545.3f, 245.9f }, { 544.1f, 228.f } },
            { 34, { 618.3f, 246.f }, { 600.25f, 228.f } },
            { 35, { 678.1f, 246.1f }, { 646.2f, 228.f } },
            { 36, { 724.55f, 246.15f }, { 681.95f, 228.f } },
            { 37, { 757.7f, 246.2f }, { 707.5f, 228.f } },
            { 38, { 777.6f, 246.25f }, { 722.8f, 228.f } },
            { 39, { 784.2f, 246.25f }, { 727.9f, 228.f } },
        } };
        /// InGameOn confirmation placements with rulers level throughout.
        constexpr std::array<RulerKey, 31> InGameRulerKeys = { {
            { 0, { 840.f, 245.3f }, { 777.1f, 228.7f } },
            { 1, { 727.2f, 245.3f }, { 673.f, 228.7f } },
            { 2, { 625.1f, 245.3f }, { 578.8f, 228.7f } },
            { 3, { 533.8f, 245.3f }, { 494.5f, 228.7f } },
            { 4, { 453.2f, 245.3f }, { 420.2f, 228.7f } },
            { 5, { 383.4f, 245.3f }, { 355.7f, 228.7f } },
            { 6, { 324.3f, 245.3f }, { 301.1f, 228.7f } },
            { 7, { 276.f, 245.3f }, { 256.5f, 228.7f } },
            { 8, { 238.3f, 245.3f }, { 221.8f, 228.7f } },
            { 9, { 211.5f, 245.3f }, { 197.f, 228.7f } },
            { 10, { 195.4f, 245.3f }, { 182.1f, 228.7f } },
            { 11, { 190.f, 245.3f }, { 177.1f, 228.7f } },
            { 21, { 181.6f, 245.3f }, { 189.8f, 228.7f } },
            { 22, { 174.2f, 245.3f }, { 200.8f, 228.7f } },
            { 23, { 167.8f, 245.3f }, { 210.5f, 228.7f } },
            { 24, { 162.4f, 245.3f }, { 218.7f, 228.7f } },
            { 25, { 157.9f, 245.3f }, { 225.3f, 228.7f } },
            { 26, { 154.4f, 245.3f }, { 230.5f, 228.7f } },
            { 27, { 152.f, 245.3f }, { 234.2f, 228.7f } },
            { 28, { 150.5f, 245.3f }, { 236.4f, 228.7f } },
            { 29, { 150.f, 245.3f }, { 237.2f, 228.7f } },
            { 30, { 281.1f, 245.3f }, { 339.8f, 228.7f } },
            { 31, { 398.4f, 245.3f }, { 431.6f, 228.7f } },
            { 32, { 501.9f, 245.3f }, { 512.6f, 228.7f } },
            { 33, { 591.6f, 245.3f }, { 582.8f, 228.7f } },
            { 34, { 667.5f, 245.3f }, { 642.1f, 228.7f } },
            { 35, { 729.6f, 245.3f }, { 690.8f, 228.7f } },
            { 36, { 777.9f, 245.3f }, { 728.5f, 228.7f } },
            { 37, { 812.4f, 245.3f }, { 755.5f, 228.7f } },
            { 38, { 833.1f, 245.3f }, { 771.8f, 228.7f } },
            { 39, { 840.f, 245.3f }, { 777.1f, 228.7f } },
        } };
        /// Optionsmenuxbox placements slightly above those in InGameOn.
        constexpr std::array<RulerKey, 31> OptionsRulerKeys = { {
            { 0, { 784.1f, 244.5f }, { 727.8f, 228.9f } },
            { 1, { 681.1f, 244.5f }, { 632.2f, 228.9f } },
            { 2, { 587.9f, 244.5f }, { 545.8f, 228.9f } },
            { 3, { 504.5f, 244.5f }, { 468.5f, 228.9f } },
            { 4, { 431.f, 244.6f }, { 400.2f, 228.9f } },
            { 5, { 367.2f, 244.6f }, { 341.1f, 228.9f } },
            { 6, { 313.2f, 244.6f }, { 291.f, 228.9f } },
            { 7, { 269.1f, 244.6f }, { 250.1f, 228.9f } },
            { 8, { 234.8f, 244.6f }, { 218.2f, 228.9f } },
            { 9, { 210.2f, 244.6f }, { 195.5f, 228.9f } },
            { 10, { 195.5f, 244.6f }, { 181.8f, 228.9f } },
            { 11, { 190.6f, 244.6f }, { 177.3f, 228.9f } },
            { 21, { 182.2f, 244.6f }, { 189.9f, 228.9f } },
            { 22, { 174.8f, 244.6f }, { 201.f, 228.9f } },
            { 23, { 168.4f, 244.6f }, { 210.6f, 228.9f } },
            { 24, { 163.f, 244.6f }, { 218.8f, 228.9f } },
            { 25, { 158.5f, 244.6f }, { 225.4f, 228.9f } },
            { 26, { 155.1f, 244.6f }, { 230.6f, 228.9f } },
            { 27, { 152.6f, 244.6f }, { 234.3f, 228.9f } },
            { 28, { 151.1f, 244.6f }, { 236.5f, 228.9f } },
            { 29, { 150.6f, 244.6f }, { 237.3f, 228.9f } },
            { 30, { 271.f, 244.6f }, { 330.5f, 228.9f } },
            { 31, { 378.7f, 244.6f }, { 413.9f, 228.9f } },
            { 32, { 473.8f, 244.5f }, { 487.4f, 228.9f } },
            { 33, { 556.1f, 244.5f }, { 551.2f, 228.9f } },
            { 34, { 625.8f, 244.5f }, { 605.1f, 228.9f } },
            { 35, { 682.8f, 244.5f }, { 649.4f, 228.9f } },
            { 36, { 727.1f, 244.5f }, { 683.6f, 228.9f } },
            { 37, { 758.8f, 244.5f }, { 708.2f, 228.9f } },
            { 38, { 777.8f, 244.5f }, { 722.9f, 228.9f } },
            { 39, { 784.1f, 244.5f }, { 727.8f, 228.9f } },
        } };

        /// Samples Main's three quadratic ease-out tweens, including the hold from 11 through 20.
        ///
        /// @param pageWidth Stage width reserved for the page to the right of the window.
        /// @param separation Distance between the two ruler origins once open.
        /// @param entrance Signed horizontal travel of the rolling bar and line before the hold.
        /// @param spread Distance each travels from the hold to the open window.
        /// @param closing Optional horizontal travel from the open pose when the rails exit asymmetrically.
        /// @return Keys indexed like the title movie's.
        constexpr auto CampaignRulers(float pageWidth, float separation, Point entrance, Point spread, std::optional<Point> closing = {})
        {
            auto keys = FrontEndRulerKeys;
            const auto& rails = InGameRulerKeys[20];
            const float right = Stage.X - pageWidth;
            const float left = right - separation;
            const RulerKey rest = { 29, { left, rails.RollingBar.Y }, { right, rails.Line.Y } };
            const RulerKey together = { 11, rest.RollingBar + Point{ spread.X, 0.f }, rest.Line - Point{ spread.Y, 0.f } };
            const RulerKey start = { 0, together.RollingBar + Point{ entrance.X, 0.f }, together.Line + Point{ entrance.Y, 0.f } };
            for (auto& key : keys)
            {
                auto from = start;
                auto to = together;
                if (key.Frame > rest.Frame)
                {
                    from = rest;
                    to = start;
                    to.Frame = 39;
                    if (closing)
                    {
                        to.RollingBar.X = rest.RollingBar.X + closing->X;
                        to.Line.X = rest.Line.X + closing->Y;
                    }
                }
                else if (key.Frame > together.Frame)
                {
                    from = together;
                    from.Frame = 20;
                    to = rest;
                }
                const float remaining = static_cast<float>(to.Frame - key.Frame) / static_cast<float>(to.Frame - from.Frame);
                const float fraction = remaining * remaining;
                key.RollingBar = to.RollingBar + (from.RollingBar - to.RollingBar) * fraction;
                key.Line = to.Line + (from.Line - to.Line) * fraction;
            }
            return keys;
        }

        /// Difficulty.Main character 36, depths 1 and 5.
        constexpr auto DifficultyRulerKeys = CampaignRulers(484.f, 46.75f, { 583.6f, 550.5f }, { 30.f, 40.f });

        /// MissionModeSelect.Main character 27, depths 979 and 1004.
        constexpr auto MissionRulerKeys = CampaignRulers(336.f, 193.15f, { 583.f, 540.f }, { 99.f, 110.f });

        /// MissionFailed.Main character 22. Its bar enters from the opposite side and exits with the line.
        constexpr auto FailureRulerKeys = CampaignRulers(373.f, 117.f, { -460.f, 620.f }, { 80.f, 60.f }, Point{ 653.4f, 472.5f });

        /// ResultsScreen.Main character 94, ResultsEasy.Main 95 and MissionModeSelect2.Main 62.
        constexpr auto ResultsRulerKeys = CampaignRulers(432.95f, 87.15f, { 614.f, 564.f }, { 50.f, 50.f });
        /// Main, character 25 in both unlock movies.
        constexpr auto RewardsRulerKeys = CampaignRulers(452.7f, 56.7f, { 613.6f, 569.05f }, { 40.f, 30.f });
        /// ChooseDifficulty opens a wider two-column page.
        constexpr auto ChangeRulerKeys = CampaignRulers(423.7f, 66.75f, { 603.6f, 560.5f }, { 30.f, 50.f });
        /// MemCardSlots.Main character 27, depths 1 and 5.
        constexpr auto SlotRulerKeys = CampaignRulers(377.95f, 112.15f, { 573.5f, 530.5f }, { 60.f, 70.f });
        /// MemCardMessage.Main character 30, depths 1 and 5.
        constexpr auto MessageRulerKeys = CampaignRulers(407.f, 82.15f, { 603.5f, 560.5f }, { 30.f, 70.f });

        /// VirtualKeyboard.Main opens the centre over frames 15 to 23 and closes after the key fade at 34.
        constexpr auto KeyboardRulerKeys = []
        {
            auto keys = FrontEndRulerKeys;
            constexpr Point Entrance = { 883.45f, 822.6f };
            constexpr Point Together = { 342.95f, 334.6f };
            constexpr Point Apart = { 111.95f, 566.1f };
            for (auto& key : keys)
            {
                if (key.Frame > 20 && key.Frame <= 29)
                {
                    key.Frame -= 6;
                }
                const auto frame = key.Frame;
                const float start = frame <= 11 ? 1.f - frame / 11.f : 0.f;
                const float spread = std::clamp((23.f - frame) / 9.f, 0.f, 1.f);
                const auto position = frame >= 34 ? Apart + (Entrance - Apart) * ((frame - 34.f) / 5.f) : Apart + (Together - Apart) * (spread * spread) + (Entrance - Together) * (start * start);
                key.RollingBar = { position.X, 244.35f };
                key.Line = { position.Y, 228.f };
            }
            return keys;
        }();

        /// Index of the open pose at Main frame 29 in each sequence.
        constexpr std::size_t RestKey = 20;
        static_assert(FrontEndRulerKeys[RestKey].Frame == 29 && InGameRulerKeys[RestKey].Frame == 29 && OptionsRulerKeys[RestKey].Frame == 29);

        /// Resolves the pair of rail trajectories.
        ///
        /// @param rulers Page movement style.
        /// @return Static sequence, defaulting to the front end.
        std::span<const RulerKey> RulerKeys(MenuRulers rulers) noexcept
        {
            switch (rulers)
            {
            case MenuRulers::Results:
                return ResultsRulerKeys;
            case MenuRulers::Rewards:
                return RewardsRulerKeys;
            case MenuRulers::ChangeDifficulty:
                return ChangeRulerKeys;
            case MenuRulers::Keyboard:
                return KeyboardRulerKeys;
            case MenuRulers::ProfileSlots:
                return SlotRulerKeys;
            case MenuRulers::StorageMessage:
                return MessageRulerKeys;
            case MenuRulers::Failure:
                return FailureRulerKeys;
            case MenuRulers::Mission:
                return MissionRulerKeys;
            case MenuRulers::Difficulty:
                return DifficultyRulerKeys;
            case MenuRulers::InGame:
                return InGameRulerKeys;
            case MenuRulers::Options:
                return OptionsRulerKeys;
            default:
                return FrontEndRulerKeys;
            }
        }

        /// Duration of one Main frame in milliseconds.
        constexpr float FrameMilliseconds = 33.f;
        /// Delay before the opening sound.
        ///
        /// @note PagePrepare starts SNDOpen with gotoAndPlay(2). The sound on frame 10 follows nine frames later.
        constexpr float OpenSoundAt = 9.f * FrameMilliseconds;
        /// Frame at which Main stops for input.
        constexpr std::uint16_t OpenFrame = 29;
        /// End of the closing animation.
        ///
        /// @note After leaving frame 29, Main's Update signals FERelease 1 at frame 39.
        constexpr std::uint16_t LastFrame = 39;
        constexpr float OpenedAt = OpenFrame * FrameMilliseconds; ///< Milliseconds from entry until Main stops open.
        /// Milliseconds of closing motion after release.
        constexpr float ClosedAt = (LastFrame - OpenFrame) * FrameMilliseconds;

        /// Evaluates the rising and falling halves of a button highlight.
        ///
        /// @param frame Nonnegative frame within the button clip.
        /// @return Highlight intensity from zero to one.
        float HighlightOf(float frame) noexcept
        {
            return frame <= HighlightFrame ? frame / HighlightFrame : std::max((ClipFrames - 1.f - frame) / HighlightFrame, 0.f);
        }
    }

    MenuPageScene::MenuPageScene(const MenuPageDesign& design) :
        MenuPageScene(design, design.Values ? ValueBoxWidth : SelectorBox.X)
    {
    }

    MenuPageScene::MenuPageScene(const MenuPageDesign& design, float valueBoxWidth) :
        MenuPageScene(design, valueBoxWidth, 0.f)
    {
    }

    MenuPageScene::MenuPageScene(const MenuPageDesign& design, float boxWidth, float headingGap) :
        focus(design.Rows.empty() ? 0 : std::min(design.Focus, design.Rows.size() - 1)),
        rowPitch(design.RowPitch),
        textAnim(design.TextAnim),
        rulerMotion(design.Rulers),
        markersTraceTitle(design.MarkersTraceTitle)
    {
        const float over = SelectorOver(rowPitch);
        NodeTree& tree = GetNodes();
        const NodeID root = tree.GetRoot();
        *tree.Edit<CanvasScaler>(root) = { .Reference = Stage, .FollowsUIScale = false };
        // From the bottom, as Main has them: the rulers, on the stage, and the page.
        const NodeID rulersStage = Box(tree, root, "rulers-stage", Stage);
        tree.EditLayout(rulersStage).Align = { 0.5f, 0.5f };

        // Under the rest, their curtains with them.
        const RulerBlueprint left = Ruler(design.LeftRuler);
        const RulerBlueprint lineRuler = Ruler(RulerType::Line);
        const RulerKey& rest = RulerKeys(rulerMotion)[RestKey];
        const float windowLeft = rest.RollingBar.X + left.GetRailEdge();
        const NodeID window = tree.Create(rulersStage, "rulers");
        Layout& windowLayout = tree.EditLayout(window);
        windowLayout.Width = Length::Fixed(rest.Line.X + lineRuler.GetRailEdge() - windowLeft);
        windowLayout.Margin.Left = windowLeft;
        for (const auto& [blueprint, at, side] : { std::tuple{ left, rest.RollingBar, 0.f }, std::tuple{ lineRuler, rest.Line, 1.f } })
        {
            const NodeID holder = tree.Create(window, "ruler");
            Layout& holderLayout = tree.EditLayout(holder);
            holderLayout.Width = Length::Fixed(0.f);
            holderLayout.Height = Length::Fixed(0.f);
            holderLayout.Align = { side, 0.f };
            holderLayout.Margin.Top = at.Y;
            blueprint.Construct(tree, holder);
            rulers[static_cast<std::size_t>(side)] = { holder, -blueprint.GetRailEdge() };
        }
        // From the ruler_ line 2's rail's back, as it carries it in and out, to the screen's
        // right edge, as high as the stage: the page, its column where the ruler has its
        // content (RulerBlueprint::ContentInset). In it,
        // the menu, the logo with the rows under it, from the top, growing down, and the
        // prompts, from the bottom, growing up. The rows show as many as fit above the
        // prompts, scrolling to the focus.
        const float pageEdge = rest.Line.X + lineRuler.GetRailBack();
        const NodeID right = tree.Create(root, "right-of-centre");
        Layout& rightLayout = tree.EditLayout(right);
        rightLayout.Width = Length::Fraction(0.5f);
        rightLayout.Height = Length::Fixed(Stage.Y);
        rightLayout.Align = { 1.f, 0.5f };
        page = tree.Create(right, "page");
        Layout& pageLayout = tree.EditLayout(page);
        pageLayout.Margin.Left = pageEdge - Stage.X / 2.f;
        pageLayout.Padding = { 0.f, PageTop, 0.f, PageBottom };

        // Main carries the page in stage units. Scale only its contents, leaving the selector
        // free to span the whole page and enough width for the widest field on a narrow TV.
        const ButtonPromptBlueprint select = ButtonPromptBlueprint::Select({});
        const float rowsIndent = select.Slot + select.Gap - FieldTextLeft;
        const float fieldWidth = std::max({ rowsIndent - SelectorInset + boxWidth + (design.Values ? lineRuler.ContentInset : 0.f), design.Title ? design.TitleField.X : 0.f, design.Body ? rowsIndent + MessageField.X : 0.f });
        const bool report = design.TextAnim == MenuTextAnim::Report;
        tree.Add<CanvasScaler>(page, CanvasScaler{ .Scaling = report ? CanvasScaler::Mode::FitContent : CanvasScaler::Mode::Bounded, .Reference = { lineRuler.ContentInset + fieldWidth, rowPitch } });
        const NodeID column = tree.Create(page, "column");
        tree.EditLayout(column).Padding.Left = lineRuler.ContentInset;
        tree.Add<Stack>(column, Stack{});

        // The menu, and over it the markers that trace it as it comes in, which start where
        // it does.
        const NodeID framed = tree.Create(column, "menu-frame");
        const NodeID menu = tree.Create(framed, "menu");
        tree.EditLayout(menu).Margin.Top = headingGap;
        tree.Add<Stack>(menu, Stack{});
        // The logo, the title and the text, each under the last, the rows under them.
        float rowsGap = 0.f;
        if (design.Logo)
        {
            const NodeID logoNode = Box(tree, menu, "logo", LogoSize * LogoScale);
            // A little in from the column; over a title, its letters where the title's start.
            tree.EditLayout(logoNode).Margin.Left = design.Title || report ? FieldTextLeft - LogoLetters * LogoScale : LogoLeft;
            if (const bjit::guest::Address logo = LogoTexture(); logo != 0)
            {
                tree.Add<Image>(logoNode, Image{ .ID = logo, .UV = LogoUV, .Tint = Shaded });
            }
            else
            {
                Logger::Warn("ui: menu page: no logo texture loaded");
            }
            rowsGap = RowsBelowLogo;
        }
        // The title's field from the column, as the prompts' glyphs, reaching down to the
        // text's; the text's where the rows' labels and the prompts' start, the rows right
        // under it. Each field holds its text, FieldInset in, wrapped across it.
        for (const auto& [shown, name, size, big, indent, field] : { std::tuple{ &design.Title, "title", TitleSize, true, 0.f, design.TitleField }, std::tuple{ &design.Body, "body", BodySize, false, rowsIndent, MessageField } })
        {
            if (!*shown)
            {
                continue;
            }
            const NodeID fieldNode = tree.Create(menu, name);
            Layout& fieldLayout = tree.EditLayout(fieldNode);
            fieldLayout.Width = Length::Fixed(field.X);
            fieldLayout.Height = Length::Fixed(field.Y);
            fieldLayout.Margin.Left = indent;
            const NodeID text = tree.Create(fieldNode, "text");
            Layout& textLayout = tree.EditLayout(text);
            textLayout.Width = Length::Fit();
            textLayout.Height = Length::Fit();
            textLayout.Margin = { FieldTextLeft, FieldInset.Y, 0.f, 0.f };
            tree.Add<Text>(text, Text{ .Size = size, .Tint = Shaded, .WrapWidth = field.X - 2.f * FieldInset.X });
            AddLabel(text, **shown, big);
            rowsGap = 0.f;
            if (!big)
            {
                continue;
            }
            title = MakeHeading(fieldNode, text);
        }

        // The rows' labels start where the prompts' do.
        rowsView = tree.Create(menu, "rows-view");
        Layout& viewLayout = tree.EditLayout(rowsView);
        // Reports have a fixed sheet and use this empty viewport as space above the prompts.
        viewLayout.Margin = { rowsIndent, report ? 0.f : rowsGap, 0.f, report ? SectionGap : rowPitch };
        // What scrolls: the selector, and over it the rows.
        rowsNode = tree.Create(rowsView, "rows");
        // On the focused row, the selector: from the page's edge, the ruler's rail's back,
        // where its left line starts, to the screen's edge.
        if (!design.Rows.empty())
        {
            selector = tree.Create(rowsNode, "selector");
            Layout& selectorLayout = tree.EditLayout(selector);
            selectorLayout.Height = Length::Fixed(SelectorHeight(rowPitch));
            const float rowsLeft = lineRuler.ContentInset + rowsIndent;
            selectorLayout.Margin = { -rowsLeft, over, 0.f, 0.f };
            tree.Add<ButtonSelector>(selector, ButtonSelector{ .Movie = ButtonSelector::Clip::Menu, .Frame = 0.f, .Lines = Shaded, .BoxWidth = boxWidth, .BoxLeft = rowsLeft - SelectorInset, .BarWidth = SelectorBarWidth });
        }
        rowList = tree.Create(rowsNode, "row-list");
        Layout& listLayout = tree.EditLayout(rowList);
        listLayout.Height = Length::Fit();
        tree.Add<Stack>(rowList, Stack{});
        // Each row across the rows: its clip, the label, which its highlight scales, and over
        // it, unscaled, its flash, where the selector's box would be on it.
        for (const MenuLabel& label : design.Rows)
        {
            const auto initial = MenuLabel::Literal({});
            AddRow(label, design.Values ? &initial : nullptr, boxWidth);
        }
        // The movie's PagePrepare focuses its first (SetFocusButton): highlighted, the
        // selector on it.
        if (!rows.empty())
        {
            Highlight(rows[focus]);
        }

        // The markers, over the menu, from its top left.
        markers = tree.Create(framed, "markers");
        Layout& markersLayout = tree.EditLayout(markers);
        markersLayout.Width = Length::Fixed(0.f);
        markersLayout.Height = Length::Fixed(0.f);
        const TextAnimTimeline* const text = Timeline(textAnim);
        for (std::size_t index = 0; index < markerNodes.size(); index++)
        {
            const Point size = index == 0 ? MarkerAcross : Point{ MarkerAcross.Y, MarkerAcross.X };
            markerNodes[index] = Box(tree, markers, "marker", size);
            tree.Add<Fill>(markerNodes[index], Fill{ .Tint = Shaded });
            tree.EditTransform(markerNodes[index]).Visible = false;
            if (!text)
            {
                continue;
            }
            // Between its own path's extremes, or, where the markers trace the title and the
            // rows together, both paths'.
            const auto extremes = [&](float Point::* axis)
            {
                const auto spans = text->SharedExtremes ? std::span(text->Markers) : std::span(text->Markers).subspan(index, 1);
                auto values = spans | std::views::join | std::views::transform(axis);
                return std::ranges::minmax(values);
            };
            const std::span<const Point> path = text->Markers[index];
            const auto [leftmost, rightmost] = extremes(&Point::X);
            const auto [top, bottom] = extremes(&Point::Y);
            sweeps[index][0].Measure(path, &Point::X, leftmost, rightmost);
            sweeps[index][1].Measure(path, &Point::Y, top, bottom);
        }

        const NodeID footer = tree.Create(column, "prompts");
        Layout& promptsLayout = tree.EditLayout(footer);
        promptsLayout.Width = Length::Fit();
        promptsLayout.Height = Length::Fit();
        const Stack vertical = { .Spacing = PromptPitch - select.Glyph.Y };
        NodeID primary = footer;
        NodeID secondary;
        if (design.ShortcutRow && design.Prompts.size() > 3)
        {
            tree.Add<Stack>(footer, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = PromptGap });
            const auto makeColumn = [&](std::string_view name)
            {
                const NodeID group = tree.Create(footer, name);
                auto& layout = tree.EditLayout(group);
                layout.Width = Length::Fit();
                layout.Height = Length::Fit();
                tree.Add<Stack>(group, vertical);
                return group;
            };
            primary = makeColumn("navigation");
            secondary = makeColumn("shortcuts");
            tree.EditLayout(primary).Minimum.X = ShortcutIndent - PromptGap;
            tree.EditLayout(secondary).Margin.Top = PromptPitch * design.ShortcutRow;
        }
        else
            tree.Add<Stack>(footer, vertical);
        for (const MenuPrompt& shown : design.Prompts)
        {
            ButtonPromptBlueprint prompt = shown.Button;
            prompt.Size = PromptSize;
            prompt.Tint = Shaded;
            const NodeID made = prompt.Construct(tree, secondary && prompts.size() >= 3 ? secondary : primary);
            prompts.push_back(made);
            AddLabel(tree.Find(made, "label"), shown.Label);
        }
        RefreshLabels();
        hasFont = SetFont();
        ShowRulers();
        ShowRows();
        ShowMarkers();
        ShowTitle();
    }

    MenuPageScene::Heading MenuPageScene::MakeHeading(NodeID fieldNode, NodeID text)
    {
        auto& tree = GetNodes();
        Heading heading;
        heading.Text = text;
        // Its flash, across the field, over the title's line: the box, and the squares
        // that sweep along it.
        heading.Flash = tree.Create(fieldNode, "flash");
        Layout& flashLayout = tree.EditLayout(heading.Flash);
        flashLayout.Height = Length::Fixed(TitleFlashHeight);
        flashLayout.Margin.Top = FieldInset.Y - TitleFlashOver;
        tree.EditTransform(heading.Flash).Visible = false;
        heading.Box = tree.Create(heading.Flash, "box");
        tree.Add<Fill>(heading.Box, Fill{ .Tint = Shaded });
        for (NodeID& square : heading.Squares)
        {
            square = tree.Create(heading.Flash, "square");
            tree.EditLayout(square).Width = Length::Fixed(FlashSquareWidth);
            tree.Add<Fill>(square, Fill{ .Tint = Shaded });
            tree.EditTransform(square).Pivot = { 0.5f, 0.5f };
        }
        return heading;
    }

    void MenuPageScene::AddRow(const MenuLabel& label, const MenuLabel* initial, float boxWidth)
    {
        auto& tree = GetNodes();
        const float width = boxWidth - 2.f * ValueInset;
        const float over = SelectorOver(rowPitch);
        const NodeID row = tree.Create(rowList, "row");
        tree.EditLayout(row).Height = Length::Fixed(rowPitch);
        tree.EditLayout(row).Width = Length::Fixed(boxWidth - SelectorInset);
        const NodeID clip = tree.Create(row, "clip");
        tree.EditLayout(clip).Width = initial ? Length::Fixed(width) : Length::Fit();
        if (initial)
        {
            tree.EditLayout(clip).Margin.Left = ValueInset - SelectorInset;
        }
        tree.EditTransform(clip).Pivot = HighlightPivot;
        const NodeID text = tree.Create(clip, "label");
        Layout& textLayout = tree.EditLayout(text);
        textLayout.Width = Length::Fit();
        textLayout.Height = Length::Fit();
        textLayout.Margin.Left = initial ? 0.f : FieldTextLeft;
        textLayout.Align.Y = 0.5f;
        // By its capitals, centred down the row, as the selector and flash are.
        tree.Add<Text>(text, Text{ .Size = RowSize, .Tint = RowTint, .Capitals = true });
        AddLabel(text, label);
        NodeID rightField = {};
        NodeID value = {};
        if (initial)
        {
            rightField = tree.Create(row, "right");
            tree.EditLayout(rightField).Width = Length::Fixed(width);
            tree.EditLayout(rightField).Margin.Left = ValueInset - SelectorInset;
            value = tree.Create(rightField, "value");
            Layout& valueLayout = tree.EditLayout(value);
            valueLayout.Width = Length::Fit();
            valueLayout.Height = Length::Fit();
            valueLayout.Align = { 1.f, 0.5f };
            tree.Add<Text>(value, Text{ .Size = RowSize, .Tint = RowTint, .Capitals = true });
            AddLabel(value, *initial);
        }
        const NodeID strip = tree.Create(row, "flash");
        Layout& stripLayout = tree.EditLayout(strip);
        stripLayout.Width = Length::Fixed(boxWidth);
        stripLayout.Margin = { -SelectorInset, over, 0.f, over };
        tree.Add<Fill>(strip, Fill{ .Tint = Shaded });
        tree.EditTransform(strip).Opacity = 0.f;
        rows.push_back({ .Node = row, .Clip = clip, .Strip = strip, .Caption = text, .Right = rightField, .Value = value, .Meter = {}, .Completed = {} });
        hasFont = false;
    }

    NodeID MenuPageScene::AddRowPrefix(std::size_t index, float width)
    {
        if (index >= rows.size() || !(width > 0.f && width < ValueWidth))
        {
            return {};
        }
        auto& tree = GetNodes();
        const auto& row = rows[index];
        const auto slot = tree.Create(row.Clip, "prefix");
        tree.EditLayout(slot).Width = Length::Fixed(width);
        tree.EditLayout(row.Caption).Margin.Left += width;
        return slot;
    }

    NodeID MenuPageScene::AddRowSuffix(std::size_t index, float width)
    {
        if (index >= rows.size() || !rows[index].Value || rows[index].Meter || !(width > 0.f && width < ValueWidth))
        {
            return {};
        }
        auto& tree = GetNodes();
        const auto& row = rows[index];
        const auto slot = tree.Create(row.Right, "suffix");
        auto& layout = tree.EditLayout(slot);
        layout.Width = Length::Fixed(width);
        layout.Align.X = 1.f;
        tree.EditLayout(row.Value).Margin.Right += width;
        return slot;
    }

    NodeID MenuPageScene::AddRowChoices(std::size_t index)
    {
        const auto slot = AddRowPrefix(index, ValueWidth - ValueInset);
        if (slot)
        {
            rows[index].WholeHighlight = false;
        }
        return slot;
    }

    void MenuPageScene::AddStatistic(const MenuLabel& label, const MenuLabel& value, bool emphasized)
    {
        AddRow(label, &value, ValueBoxWidth);
        auto& tree = GetNodes();
        auto& row = rows.back();
        tree.Edit<Text>(row.Value)->Tint = Shaded;
        if (emphasized)
        {
            tree.Edit<Text>(row.Caption)->Tint = Shaded;
        }
    }

    NodeID MenuPageScene::AddWindowContent()
    {
        auto& tree = GetNodes();
        const auto slot = tree.Create(tree.Parent(rulers.front().Holder), "window-content");
        tree.MoveBefore(slot, rulers.front().Holder);
        ClipWindowContent(slot);
        return slot;
    }

    void MenuPageScene::ClipWindowContent(NodeID content)
    {
        auto& tree = GetNodes();
        const auto offset = [&](const RulerHolder& ruler)
        {
            return tree.GetTransform(ruler.Holder).Translation.X - ruler.Across;
        };
        const auto bounds = tree.Slot(content);
        const float left = std::max(0.f, offset(rulers.front()));
        const float right = std::min(bounds.Width, bounds.Width + offset(rulers.back()));
        const Rect clip = { left, 0.f, std::max(0.f, right - left), bounds.Height };
        if (tree.GetTransform(content).Clip != clip)
        {
            tree.EditTransform(content).Clip = clip;
        }
    }

    NodeID MenuPageScene::AddSection(Section location)
    {
        NodeTree& tree = GetNodes();
        const NodeID section = tree.Create(tree.Parent(rowsView), "section");
        tree.Add<Stack>(section, Stack{});
        const bool values = !rows.empty() && rows.front().Value;
        Layout& layout = tree.EditLayout(section);
        layout.Height = Length::Fit();
        layout.Margin.Left = tree.GetLayout(rowsView).Margin.Left + (values ? ValueInset - SelectorInset : FieldTextLeft);
        if (location == Section::Heading)
        {
            layout.Margin.Left = FieldTextLeft;
        }
        if (location == Section::AbovePrompts)
        {
            tree.MoveAfter(section, rowsView);
            tree.EditLayout(rowsView).Margin.Bottom = SectionGap;
            layout.Margin.Bottom = SectionGap;
        }
        else if (location != Section::BelowRows)
        {
            tree.MoveBefore(section, rowsView);
        }
        else
        {
            tree.MoveAfter(section, rowsView);
            Layout& view = tree.EditLayout(rowsView);
            view.Maximum.Y = rowPitch * static_cast<float>(rows.size());
            view.Margin.Bottom = 0.f;
        }
        return section;
    }

    NodeID MenuPageScene::AddCaption(NodeID parent, const MenuLabel& label, Colour tint, float wrapWidth)
    {
        return AddCaption(parent, label, tint, wrapWidth, false);
    }

    NodeID MenuPageScene::AddCaption(NodeID parent, const MenuLabel& label, Colour tint, float wrapWidth, bool big)
    {
        NodeTree& tree = GetNodes();
        const NodeID node = tree.Create(parent, "caption");
        Layout& layout = tree.EditLayout(node);
        layout.Width = Length::Fit();
        layout.Height = Length::Fit();
        tree.Add<Text>(node, Text{ .Size = BodySize, .Tint = tint, .WrapWidth = wrapWidth, .Capitals = wrapWidth == 0.f });
        AddLabel(node, label, big);
        return node;
    }

    MenuPageScene::Heading MenuPageScene::AddHeading(NodeID parent, const MenuLabel& label)
    {
        auto& tree = GetNodes();
        const auto field = tree.Create(parent, "heading");
        tree.EditLayout(field).Width = Length::Fixed(ValueWidth);
        tree.EditLayout(field).Height = Length::Fixed(TitleFlashHeight);
        const auto node = tree.Create(field, "text");
        tree.EditLayout(node).Margin.Top = FieldInset.Y;
        tree.Add<Text>(node, Text{ .Size = TitleSize, .Tint = Shaded });
        AddLabel(node, label, true);
        return MakeHeading(field, node);
    }

    void MenuPageScene::ShowMenu(bool visible)
    {
        auto& tree = GetNodes();
        tree.EditTransform(tree.Parent(rulers.front().Holder)).Visible = visible;
        tree.EditTransform(page).Visible = visible;
    }

    void MenuPageScene::ShowControls(bool visible)
    {
        NodeTree& tree = GetNodes();
        if (selector)
        {
            tree.EditTransform(selector).Visible = visible;
        }
        for (const auto prompt : prompts)
        {
            tree.EditTransform(prompt).Visible = visible;
        }
    }

    void MenuPageScene::SetMuted(std::size_t index, bool muted)
    {
        if (index < rows.size())
        {
            GetNodes().EditTransform(rows[index].Node).Opacity = muted ? DisabledAlpha : 1.f;
        }
    }

    bool MenuPageScene::Activate(black::FrontEnd& frontEnd, const MenuButton& button)
    {
        return Activate(frontEnd, button.Action);
    }

    bool MenuPageScene::Activate(black::FrontEnd& frontEnd, const MenuAction& action)
    {
        if (const auto* opening = std::get_if<OpenPage>(&action))
        {
            return frontEnd.Open(opening->Page);
        }
        if (const auto* callback = std::get_if<MenuCallback>(&action))
        {
            return *callback && (*callback)(frontEnd);
        }
        return false;
    }

    void MenuPageScene::AddLabel(NodeID node, const MenuLabel& label, bool big)
    {
        Label added = { .Node = node, .From = label.From, .Key = {}, .Game = {}, .Revision = {}, .Big = big };
        if (label.From == MenuLabel::Source::GameString)
        {
            added.Game = label.Value.empty() ? GameStringText(node, label.ID) : GameStringText(node, label.Value);
        }
        else if (label.From == MenuLabel::Source::Text || label.From == MenuLabel::Source::Caption)
        {
            added.Key = label.Value;
        }
        else if (Text* const text = GetNodes().Edit<Text>(node))
        {
            text->Value = label.Value;
        }
        labels.push_back(std::move(added));
        hasFont = false;
    }

    void MenuPageScene::RefreshLabels()
    {
        const I18n& texts = GetRuntime().GetTexts();
        for (Label& label : labels)
        {
            if (label.From == MenuLabel::Source::GameString)
            {
                label.Game.Refresh(GetNodes());
            }
            else if ((label.From == MenuLabel::Source::Text || label.From == MenuLabel::Source::Caption) && label.Revision != texts.GetRevision())
            {
                label.Revision = texts.GetRevision();
                if (Text* const text = GetNodes().Edit<Text>(label.Node))
                {
                    text->Value = label.From == MenuLabel::Source::Caption ? texts.Caption(label.Key, true) : texts.Text({}, label.Key);
                }
            }
        }
    }

    float MenuPageScene::GetMainFrame() const noexcept
    {
        // Main's frame on the movie's clock, drawn between frames: before the page runs, its
        // first; open, its frame 29; let go, its closing's.
        const float elapsedFrames = std::max(played, 0.f) / FrameMilliseconds;
        return released ? std::min(OpenFrame + elapsedFrames, static_cast<float>(LastFrame)) : std::min(elapsedFrames, static_cast<float>(OpenFrame));
    }

    void MenuPageScene::SetWorldPreview(bool hold) noexcept
    {
        preview = hold ? Preview::Hold : Preview::Transition;
    }

    float MenuPageScene::ArrangePreview(float left, float right)
    {
        constexpr float Duration = 350.f;     ///< Milliseconds on the menu clock.
        constexpr float Start = 0.045f;       ///< Left edge relative to the entire viewport.
        constexpr float End = 0.53f;          ///< Right edge relative to the entire viewport.
        constexpr float CurtainAlpha = 0.97f; ///< Contrast over a bright world.
        constexpr float MinimumSpan = 190.f;  ///< Room for a progress meter and a scrolling caption.
        NodeTree& tree = GetNodes();
        const float half = tree.Slot(tree.Parent(page)).Width;
        if (half <= 0.f)
            return 0.f;

        const float progress = std::min(1.f, played / Duration);
        const float ramp = released ? 1.f - progress : progress;
        const float t = preview == Preview::Hold ? 1.f : ramp;
        const float open = t * t * (3.f - 2.f * t);
        const float inset = half - Stage.X * 0.5f;
        const float edge = std::lerp(left, Start * 2.f * half - inset, open);
        const float shift = (End * 2.f * half - inset - right) * open;
        const float span = right + shift - edge;
        const auto window = tree.Parent(rulers.front().Holder);
        const auto line = Ruler(RulerType::Line);
        const float margin = right - Stage.X * 0.5f + line.GetRailBack() - line.GetRailEdge();
        const float room = half - margin;
        const float padding = 2.f * line.ContentInset + tree.GetLayout(rowsView).Margin.Left - SelectorInset;
        const float scale = std::max(0.01f, std::min(tree.GetSurface().UIScale, room / (ValueBoxWidth + padding)));
        // The box ends the same distance from the right edge as it starts from
        // the inside of the rail. Leave the value column there as the view opens.
        const float arm = padding - line.ContentInset;
        const float width = std::max(MinimumSpan, (room - shift) / scale - 2.f * arm);
        if (tree.GetLayout(window).Margin.Left == edge && tree.GetLayout(window).Width.Value == span &&
            (rows.empty() || tree.GetLayout(rows.front().Strip).Width.Value == width))
            return open;

        auto& layout = tree.EditLayout(window);
        layout.Margin.Left = edge;
        layout.Width = Length::Fixed(span);
        tree.EditLayout(page).Margin.Left = margin + shift;
        tree.Edit<CanvasScaler>(page)->Reference.X = 2.f * arm + width;
        for (const auto& ruler : rulers)
        {
            const auto sheet = tree.Find(tree.FirstChild(ruler.Holder), "curtain");
            tree.Edit<Fill>(sheet)->Tint[3] = std::lerp(line.Curtain[3], CurtainAlpha, open);
        }

        // Only the space between the two fields contracts. Both hit testing and the
        // reveal markers use the same boxes as the scrolling text and the selector.
        if (selector)
            tree.Edit<ButtonSelector>(selector)->BoxWidth = width;
        for (const auto& row : rows)
        {
            tree.EditLayout(row.Node).Width = Length::Fixed(width - SelectorInset);
            tree.EditLayout(row.Clip).Width = Length::Fixed(width - 2.f * ValueInset);
            tree.EditLayout(row.Right).Width = Length::Fixed(width - 2.f * ValueInset);
            tree.EditLayout(row.Strip).Width = Length::Fixed(width);
        }
        return open;
    }

    void MenuPageScene::ShowRulers()
    {
        const float frame = GetMainFrame();
        const float whole = std::floor(frame);
        const std::span<const RulerKey> keys = RulerKeys(rulerMotion);
        const RulerKey& rest = keys[RestKey];
        const RulerKey& from = HeldKey(keys, static_cast<std::uint32_t>(whole));
        const RulerKey& to = HeldKey(keys, static_cast<std::uint32_t>(whole) + 1);
        const float u = frame - whole;
        const std::array<Point, 2> moved = { from.RollingBar + (to.RollingBar - from.RollingBar) * u - rest.RollingBar, from.Line + (to.Line - from.Line) * u - rest.Line };
        NodeTree& tree = GetNodes();
        const float open = preview == Preview::None ? 0.f : ArrangePreview(rest.RollingBar.X - rulers.front().Across, rest.Line.X - rulers.back().Across);
        for (std::size_t index = 0; index < rulers.size(); index++)
        {
            const Point translation = { rulers[index].Across + moved[index].X * (1.f - open), moved[index].Y };
            if (tree.GetTransform(rulers[index].Holder).Translation != translation)
            {
                tree.EditTransform(rulers[index].Holder).Translation = translation;
            }
        }
        // Main moves the logo, TextAnim and the prompts across with the ruler_ line 2, each
        // within a few units of it.
        const Point carried = { std::max(moved[1].X, moved[1].X * (1.f - open)), 0.f };
        if (tree.GetTransform(page).Translation != carried)
        {
            tree.EditTransform(page).Translation = carried;
        }
    }

    void MenuPageScene::Advance(float frames)
    {
        for (Row& row : rows)
        {
            if (!row.Playing)
            {
                continue;
            }
            const float was = row.Frame;
            row.Frame += frames;
            // Its 10th frame stops it; past its last, it is back on its first, which stops it.
            if (was < HighlightFrame && row.Frame >= HighlightFrame)
            {
                row.Frame = HighlightFrame;
                row.Playing = false;
            }
            else if (row.Frame >= ClipFrames)
            {
                row.Frame = 0.f;
                row.Playing = false;
            }
        }
        if (scanning)
        {
            // Past its last frame, it is back on its first, which stops it.
            scan += frames;
            if (scan >= ButtonSelector::ScanFrames + 1.f)
            {
                scan = 0.f;
                scanning = false;
            }
        }
    }

    std::size_t MenuPageScene::GetRowsShown() const
    {
        const float height = GetNodes().Slot(rowsView).Height;
        return std::min(rows.size(), std::max<std::size_t>(static_cast<std::size_t>(std::floor(height / rowPitch)), 1));
    }

    void MenuPageScene::ShowRows()
    {
        NodeTree& tree = GetNodes();
        // Scrolled so that the focus shows, a row at a time, once laid out.
        if (!rows.empty() && tree.Slot(rowsView).Height > 0.f)
        {
            const std::size_t shown = GetRowsShown();
            if (focus < firstRow)
            {
                firstRow = focus;
            }
            else if (focus < rows.size() && focus >= firstRow + shown)
            {
                firstRow = focus + 1 - shown;
            }
            firstRow = std::min(firstRow, rows.size() - shown);
            // Across, all the page has and the selector's left line past it; down, the rows
            // that show whole, the highlight's growth and the selector's box over them.
            const Rect& view = tree.Slot(rowsView);
            const std::optional<Rect> clip = Rect{ -Stage.X, -ViewAbove, view.Width + 2.f * Stage.X, static_cast<float>(shown) * rowPitch + 2.f * ViewAbove };
            if (tree.GetTransform(rowsView).Clip != clip)
            {
                tree.EditTransform(rowsView).Clip = clip;
            }
            // Gliding to it with the selector, as the focused row highlights.
            const float target = -static_cast<float>(firstRow) * rowPitch;
            const float progress = GetGlide();
            if (!scrollFrom || progress >= 1.f)
            {
                scrollFrom = target;
            }
            scroll = *scrollFrom + (target - *scrollFrom) * progress;
            const Point scrolled = { 0.f, scroll };
            if (tree.GetTransform(rowsNode).Translation != scrolled)
            {
                tree.EditTransform(rowsNode).Translation = scrolled;
            }
        }

        for (std::size_t index = 0; index < rows.size(); index++)
        {
            const Row& row = rows[index];
            // TextAnim shows it at once, at its frame, its flash over it.
            const TextAnimTimeline* const text = Timeline(textAnim);
            const std::size_t visibleIndex = index - std::min(index, firstRow);
            const auto reveal = visibleIndex + (textAnim == MenuTextAnim::Statistics && visibleIndex > 0 ? 1u : 0u);
            const float since = text && textFrame < TextFrames(textAnim) ? textFrame - (text->RowsShownAt + RowsShownApart * static_cast<float>(reveal)) : static_cast<float>(StripOpacity.size());
            const float highlighted = row.WholeHighlight ? HighlightOf(row.Frame) : 0.f;
            Transform transform = tree.GetTransform(row.Clip);
            const float alpha = row.Available ? 1.f : DisabledAlpha;
            transform.Opacity = since >= 0.f ? alpha : 0.f;
            transform.Scale = { 1.f + HighlightScale * highlighted, 1.f + HighlightScale * highlighted };
            // Apt adds to the colours it draws at half intensity.
            const float ink = row.Available ? highlighted : 1.f;
            const float add = HighlightAdd * ink * Shaded[0];
            transform.Colour = { .Multiply = { 1.f - ink, 1.f - ink, 1.f - ink }, .Add = { add, add, add } };
            if (row.Right)
            {
                ShowFields(row, focus == index, transform);
            }
            else if (tree.GetTransform(row.Clip) != transform)
            {
                tree.EditTransform(row.Clip) = transform;
            }
            const float flash = RowFlashOpacity(since);
            if (tree.GetTransform(row.Strip).Opacity != flash)
            {
                tree.EditTransform(row.Strip).Opacity = flash;
            }
        }
    }

    void MenuPageScene::SetPrompt(std::size_t index, bool enabled, std::string_view caption)
    {
        if (index < prompts.size())
        {
            if (!caption.empty())
            {
                auto& tree = GetNodes();
                const NodeID node = tree.Find(prompts[index], "label");
                const auto* label = std::as_const(tree).GetComponent<Text>(node);
                if (label && label->Value != caption)
                {
                    tree.Edit<Text>(node)->Value = caption;
                }
            }
            const float alpha = enabled ? 1.f : DisabledAlpha;
            if (GetNodes().GetTransform(prompts[index]).Opacity != alpha)
            {
                GetNodes().EditTransform(prompts[index]).Opacity = alpha;
            }
        }
    }

    void MenuPageScene::SetPromptVisible(std::size_t index, bool visible)
    {
        if (index < prompts.size() && GetNodes().GetTransform(prompts[index]).Visible != visible)
            GetNodes().EditTransform(prompts[index]).Visible = visible;
    }

    void MenuPageScene::SetAvailable(std::size_t index, bool available)
    {
        if (index >= rows.size() || rows[index].Available == available)
        {
            return;
        }
        Row& row = rows[index];
        row.Available = available;
        if (available)
        {
            if (focus == rows.size())
            {
                focus = index;
                focusedSeconds = 0.f;
                Highlight(row);
            }
            return;
        }

        // A disabled row leaves the highlight timeline immediately, including during a focus change.
        row.Playing = false;
        row.Frame = 0.f;
        if (focus != index)
            return;
        Move(1, false);
        if (focus == index)
        {
            focus = rows.size();
            scanning = false;
            scan = 0.f;
            selectorFrom.reset();
        }
    }

    void MenuPageScene::SetValue(std::size_t index, std::string value, bool available, bool adjustable)
    {
        if (index >= rows.size() || !rows[index].Value)
        {
            return;
        }
        Row& row = rows[index];
        row.Adjustable = adjustable;
        SetAvailable(index, available);
        NodeTree& tree = GetNodes();
        const Text* const current = std::as_const(tree).GetComponent<Text>(row.Value);
        if (current && current->Value != value)
        {
            tree.Edit<Text>(row.Value)->Value = std::move(value);
            if (focus == index)
            {
                focusedSeconds = 0.f;
            }
        }
    }

    void MenuPageScene::SetProgress(std::size_t index, float fraction)
    {
        if (index >= rows.size() || !rows[index].Right)
            return;
        Row& row = rows[index];
        const bool active = fraction >= 0.f;
        if (!row.Meter && !active)
            return;
        NodeTree& tree = GetNodes();
        if (!row.Meter)
        {
            row.Meter = tree.Create(row.Right, "progress");
            auto& frame = tree.EditLayout(row.Meter);
            frame.Width = Length::Fixed(120.f);
            frame.Height = Length::Fixed(11.f);
            frame.Align = { 1.f, 0.5f };
            frame.Padding = { 1.f, 1.f, 1.f, 1.f };
            tree.Add<Fill>(row.Meter, Fill{ .Tint = ShadedFromARGB(0xFFBABABA) });
            const auto track = tree.Create(row.Meter, "track");
            tree.EditLayout(track).Padding = { 1.f, 1.f, 1.f, 1.f };
            tree.Add<Fill>(track, Fill{ .Tint = RGBA(0, 0, 0) });
            row.Completed = tree.Create(track, "complete");
            tree.EditLayout(row.Completed).Width = Length::Fraction(0.f);
            tree.Add<Fill>(row.Completed, Fill{ .Tint = Shaded });
        }
        if (tree.GetTransform(row.Meter).Visible != active)
            tree.EditTransform(row.Meter).Visible = active;
        if (active && tree.GetLayout(row.Completed).Width.Value != std::min(1.f, fraction))
            tree.EditLayout(row.Completed).Width = Length::Fraction(std::min(1.f, fraction));
    }

    void MenuPageScene::ShowFields(const Row& row, bool selected, const Transform& highlight)
    {
        NodeTree& tree = GetNodes();
        // Keep each outer edge stationary even while both captions grow. Offer unused
        // space to the other field before clipping either of them.
        const float prefix = tree.GetLayout(row.Caption).Margin.Left;
        const float labelWidth = tree.Measured(row.Caption).X + prefix;
        const float suffix = tree.GetLayout(row.Value).Margin.Right;
        const float valueWidth = row.Meter && tree.GetTransform(row.Meter).Visible ? tree.GetLayout(row.Meter).Width.Value : tree.Measured(row.Value).X + suffix;
        const float width = tree.GetLayout(row.Clip).Width.Value;
        const float usable = (width - (valueWidth > 0.f ? ValueGap : 0.f)) / highlight.Scale.X;
        constexpr float MinimumValueShare = 0.45f;
        const float right = std::min(valueWidth, std::max(usable * MinimumValueShare, usable - labelWidth));
        const float left = usable - right;
        const auto field = [&](NodeID box, NodeID text, float measured, float space, bool trailing)
        {
            Transform style = highlight;
            if (trailing && row.Meter && tree.GetTransform(row.Meter).Visible)
            {
                // Disabled labels use one ink for every pixel. Keep the track and fill distinct.
                style.Colour = {};
                style.Opacity = highlight.Opacity > 0.f ? 1.f : 0.f;
            }
            style.Pivot.X = trailing ? 1.f : 0.f;
            const float overflow = std::max(0.f, measured - space);
            float shift = 0.f;
            if (selected && overflow > 0.f)
            {
                const float leg = ScrollPause + overflow / ScrollSpeed;
                const float phase = std::fmod(focusedSeconds, 2.f * leg);
                shift = std::max(0.f, (std::min(phase, 2.f * leg - phase) - ScrollPause) * ScrollSpeed);
            }
            style.Clip = Rect{ trailing ? width - space : 0.f, 0.f, space, rowPitch };
            if (tree.GetTransform(box) != style)
            {
                tree.EditTransform(box) = style;
            }
            // An overflowing right-aligned field starts with its first glyph, just like the label.
            const float offset = trailing ? overflow - shift : -shift;
            if (tree.GetTransform(text).Translation.X != offset)
            {
                tree.EditTransform(text).Translation.X = offset;
            }
        };
        field(row.Clip, row.Caption, labelWidth, left, false);
        field(row.Right, row.Value, valueWidth, right, true);
        if (prefix > 0.f)
        {
            const float shift = -tree.GetTransform(row.Caption).Translation.X;
            const Rect clip = { shift, 0.f, std::max(0.f, left - prefix), rowPitch };
            if (tree.GetTransform(row.Caption).Clip != clip)
            {
                tree.EditTransform(row.Caption).Clip = clip;
            }
        }
        if (suffix > 0.f)
        {
            // The value's own extent, left of the suffix, as the prefix's caption is right of it.
            const float measured = tree.Measured(row.Value).X;
            const float offset = tree.GetTransform(row.Value).Translation.X;
            const Rect clip = { measured + suffix - right - offset, 0.f, std::max(0.f, right - suffix), rowPitch };
            if (tree.GetTransform(row.Value).Clip != clip)
            {
                tree.EditTransform(row.Value).Clip = clip;
            }
        }
    }

    void MenuPageScene::ShowMarkers()
    {
        NodeTree& tree = GetNodes();
        const TextAnimTimeline* const text = Timeline(textAnim);
        const float frame = text ? textFrame - text->MarkersFrom : -1.f;
        const auto keys = text ? static_cast<float>(text->Markers[0].size()) : 0.f;
        const bool shown = text && frame >= 0.f && frame < keys + static_cast<float>(MarkersFlicker.size()) - 1.f && !rows.empty() && tree.Slot(rowsView).Height > 0.f;
        for (const NodeID marker : markerNodes)
        {
            if (tree.GetTransform(marker).Visible != shown)
            {
                tree.EditTransform(marker).Visible = shown;
            }
        }
        if (!shown)
        {
            return;
        }
        // Around the flashes of the rows that show, as the view has them, in the menu's
        // units, which the markers' node starts at; where they trace the title too, from the
        // top of its flash, as wide as either.
        const Point rowsOrigin = tree.Slot(rowsView).GetOrigin() + tree.Slot(rowsNode).GetOrigin() + tree.GetTransform(rowsNode).Translation + tree.Slot(rowList).GetOrigin();
        const std::size_t last = firstRow + GetRowsShown() - 1;
        const Rect first = tree.Slot(rows[firstRow].Strip);
        const Rect end = tree.Slot(rows[last].Strip);
        Point top = rowsOrigin + tree.Slot(rows[firstRow].Node).GetOrigin() + first.GetOrigin();
        Point bottom = rowsOrigin + tree.Slot(rows[last].Node).GetOrigin() + end.GetOrigin() + end.GetSize();
        if (markersTraceTitle && title.Flash)
        {
            const NodeID field = tree.Parent(title.Flash);
            const Rect flash = tree.Slot(title.Flash);
            const Point flashTop = tree.Slot(field).GetOrigin() + flash.GetOrigin();
            top = { std::min(top.X, flashTop.X), flashTop.Y };
            bottom.X = std::max(bottom.X, flashTop.X + flash.Width);
        }
        const float opacity = frame < keys ? 1.f : HeldAt(MarkersFlicker, frame - keys);
        const float whole = std::min(std::floor(frame), keys - 1.f);
        const float u = std::min(frame - whole, 1.f);
        const auto index = static_cast<std::size_t>(whole);
        const std::size_t next = std::min(index + 1, text->Markers[0].size() - 1);
        for (std::size_t marker = 0; marker < markerNodes.size(); marker++)
        {
            const std::span<const Point> path = text->Markers[marker];
            const auto& [across, down] = sweeps[marker];
            const Point size = tree.Slot(markerNodes[marker]).GetSize();
            const auto place = [&](std::size_t at)
            {
                return Point{ across.Place(at, path[at].X, top.X, bottom.X, 0.f, size.X), down.Place(at, path[at].Y, top.Y, bottom.Y, 0.f, size.Y) };
            };
            const Point from = place(index);
            Transform transform = tree.GetTransform(markerNodes[marker]);
            transform.Translation = from + (place(next) - from) * u;
            transform.Opacity = opacity;
            if (tree.GetTransform(markerNodes[marker]) != transform)
            {
                tree.EditTransform(markerNodes[marker]) = transform;
            }
        }
    }

    void MenuPageScene::ShowTitle()
    {
        const auto* text = Timeline(textAnim);
        ShowHeading(title, text ? text->TitleShownAt : 0.f);
    }

    void MenuPageScene::ShowHeading(const Heading& heading, float at, float lead)
    {
        if (!heading.Text)
        {
            return;
        }
        auto& tree = GetNodes();
        const float since = Timeline(textAnim) || textAnim == MenuTextAnim::Report ? textFrame - at : TitleFlashFrames;
        const float opacity = since >= 0.f ? 1.f : 0.f;
        if (tree.GetTransform(heading.Text).Opacity != opacity)
        {
            tree.EditTransform(heading.Text).Opacity = opacity;
        }
        ShowFlash(heading, since + lead);
    }

    float MenuPageScene::RowFlashOpacity(float since)
    {
        return since >= 0.f ? HeldAt(StripOpacity, since) : 0.f;
    }

    void MenuPageScene::ShowFlash(const Heading& heading, float since)
    {
        auto& tree = GetNodes();
        const bool flashing = since >= 0.f && since < TitleFlashFrames && tree.Slot(heading.Flash).Width > 0.f;
        if (tree.GetTransform(heading.Flash).Visible != flashing)
        {
            tree.EditTransform(heading.Flash).Visible = flashing;
        }
        if (!flashing)
        {
            return;
        }
        const float box = HeldAt(FlashBoxOpacity, since);
        if (tree.GetTransform(heading.Box).Opacity != box)
        {
            tree.EditTransform(heading.Box).Opacity = box;
        }
        // The five strokes finish side by side on frame 10. Fit their centres and widths
        // to the same field so that a short caption keeps the separation between strokes.
        constexpr float LastStrokeFrame = 10.f;
        constexpr float FinalWidth = FlashSquareWidth * 4.f;
        const float span = textAnim == MenuTextAnim::Report ? 320.f : 300.f;
        const float fit = tree.Slot(heading.Flash).Width / span;
        for (std::size_t square = 0; square < heading.Squares.size(); ++square)
        {
            Transform transform = tree.GetTransform(heading.Squares[square]);
            const float start = static_cast<float>(square);
            if (since < start || since >= LastStrokeFrame + 1.f)
            {
                transform.Opacity = 0.f;
            }
            else
            {
                const auto& stroke = FlashSquares[square];
                const float progress = Eased(Curve::EaseOut, (since - start) / (LastStrokeFrame - start));
                const float finish = span - FinalWidth * (start + 0.5f);
                const float centre = std::lerp(stroke.Start, finish, progress) * fit;
                transform.Translation = { centre - FlashSquareWidth / 2.f, 0.f };
                transform.Scale = { std::lerp(1.f, 4.f, progress) * fit, 1.f };
                transform.Opacity = stroke.Opacity;
            }
            if (tree.GetTransform(heading.Squares[square]) != transform)
            {
                tree.EditTransform(heading.Squares[square]) = transform;
            }
        }
    }

    void MenuPageScene::ShowSelector()
    {
        if (!selector)
        {
            return;
        }
        NodeTree& tree = GetNodes();
        // Main's frame 29 plays it, from its next frame, until it stops open; Main's frame 30,
        // as the page is let go, sends it to its 11th, which shows nothing.
        float frame = 0.f;
        if (!released && focus < rows.size())
        {
            frame = std::clamp((played - OpenedAt) / FrameMilliseconds, 0.f, ButtonSelector::OpenFrame);
        }
        if (const ButtonSelector* const drawnSelector = std::as_const(tree).GetComponent<ButtonSelector>(selector); drawnSelector && (drawnSelector->Frame != frame || drawnSelector->Scan != scan))
        {
            ButtonSelector* const edited = tree.Edit<ButtonSelector>(selector);
            edited->Frame = frame;
            edited->Scan = scan;
        }
        // Not until the rows are laid out.
        if (focus >= rows.size() || GetNodes().Slot(rowsView).Height <= 0.f)
        {
            return;
        }

        // Down the rows, gliding to the focused one as its clip highlights, by its frame over
        // its 10th (InterpSelector), and on it once it is (LockSelectorPos).
        const float target = tree.Slot(rowList).Y + tree.Slot(rows[focus].Node).Y;
        const float progress = GetGlide();
        if (!selectorFrom || progress >= 1.f)
        {
            selectorFrom = target;
        }
        selectorTop = *selectorFrom + (target - *selectorFrom) * progress;
        const Point translation = { 0.f, selectorTop };
        if (tree.GetTransform(selector).Translation != translation)
        {
            tree.EditTransform(selector).Translation = translation;
        }
    }

    float MenuPageScene::GetGlide() const noexcept
    {
        if (focus >= rows.size())
            return 1.f;
        const Row& focusedRow = rows[focus];
        return focusedRow.Playing && focusedRow.Frame < HighlightFrame ? std::min((focusedRow.Frame + 1.f) / (HighlightFrame + 1.f), 1.f) : 1.f;
    }

    bool MenuPageScene::SetFont()
    {
        const GPointer<const Font> font = GetMenuFont();
        const GPointer<const Font> big = GetBigFont();
        if (!font || !big)
        {
            return false;
        }
        for (const Label& label : labels)
        {
            if (Text* const text = GetNodes().Edit<Text>(label.Node))
            {
                text->Font = (label.Big ? big : font).GetAddress();
            }
        }
        hasFont = true;
        return true;
    }

    void MenuPageScene::Prepare(FrontEnd&)
    {
        played = 0.f;
        textFrame = 0.f;
        if (!interface::MenuTiming::HasAnimations())
        {
            // The first update plays the cue. The game can release a prepared page before it ever shows.
            played = OpenedAt;
            textFrame = TextFrames(textAnim);
        }
    }

    std::size_t MenuPageScene::GetFocus() const noexcept
    {
        return focus;
    }

    float MenuPageScene::GetValueWidth() const
    {
        return rows.empty() ? ValueWidth : GetNodes().GetLayout(rows.front().Clip).Width.Value;
    }

    void MenuPageScene::Update(const scene::FrameTime& time, scene::SceneInput& input)
    {
        if (!released)
        {
            SamplePointer(input);
        }
        if (!hasFont)
        {
            SetFont();
        }
        RefreshLabels();
        focusedSeconds += time.Delta;
        // The clips play on the movie's clock; with animations off, they are where they stop.
        const bool animate = interface::MenuTiming::HasAnimations();
        const float elapsed = MovieMilliseconds(time.Delta);
        frameStep = animate ? elapsed / FrameMilliseconds : 0.f;
        Advance(animate ? frameStep : ClipFrames + ButtonSelector::ScanFrames);
        ShowRulers();
        ShowRows();
        ShowMarkers();
        ShowTitle();
        ShowSelector();
        if (released)
        {
            const float step = animate ? elapsed : ClosedAt;
            played += step;
            textFrame = std::min(textFrame + step / FrameMilliseconds, TextFrames(textAnim));
            return;
        }
        const FrontEnd* const frontEnd = FrontEnd::Get();
        if (!frontEnd || frontEnd->PageState != FrontEnd::RunningPage)
        {
            return;
        }
        played += elapsed;
        textFrame = animate ? std::min(textFrame + frameStep, TextFrames(textAnim)) : TextFrames(textAnim);
        if (!openSounded && played >= OpenSoundAt)
        {
            openSounded = true;
            Play(black::FrontEnd::Sound::Expand);
        }
    }

    std::optional<std::size_t> MenuPageScene::PointAt(const Pointer& gesture, MenuInput& command)
    {
        if (gesture.Wheel)
        {
            command = gesture.Wheel > 0 ? MenuInput::Up : MenuInput::Down;
            return {};
        }
        const auto& tree = GetNodes();
        if (gesture.Clicked)
        {
            for (std::size_t index = 0; index < prompts.size(); ++index)
            {
                const auto button = prompts[index];
                if (!HitTest(tree, button, gesture.Position) || tree.GetTransform(button).Opacity < 1.f)
                {
                    continue;
                }
                if (index >= 3)
                {
                    return index - 3;
                }
                // Short footers can omit navigation or confirmation. The glyph retains its
                // controller binding even while the keyboard legend is displayed.
                const auto* glyph = tree.GetComponent<ButtonGlyph>(tree.Find(button, "glyph"));
                if (glyph && glyph->Button == ButtonPromptBlueprint::Back({}).Button)
                {
                    command = MenuInput::Back;
                }
                else if (glyph && glyph->Button == ButtonPromptBlueprint::Confirm({}).Button)
                {
                    command = MenuInput::Confirm;
                }
                else if (glyph && glyph->Button == ButtonPromptBlueprint::Select({}).Button)
                {
                    command = MenuInput::Down;
                }
                return {};
            }
        }
        if (!selector)
        {
            if (gesture.Clicked)
            {
                const auto content = tree.Find(tree.Parent(rulers.front().Holder), "window-content");
                if (content && HitTest(tree, content, gesture.Position))
                {
                    command = MenuInput::Confirm;
                }
            }
            return {};
        }
        const auto end = std::min(rows.size(), firstRow + GetRowsShown());
        for (auto index = firstRow; index < end; ++index)
        {
            const auto& row = rows[index];
            if (row.Available && tree.Opacity(row.Clip) > 0.f && HitTest(tree, row.Node, gesture.Position))
            {
                SelectRow(index, true);
                if (gesture.Clicked)
                {
                    command = MenuInput::Confirm;
                    if (row.Adjustable && HitTest(tree, row.Value, gesture.Position))
                    {
                        const auto& clip = tree.GetTransform(row.Right).Clip;
                        const auto& field = tree.Slot(row.Value);
                        const float shown = clip ? std::min(clip->Width, field.Width) : field.Width;
                        const float middle = tree.World(row.Right).Apply({ tree.Slot(row.Right).Width - shown * 0.5f, 0.f }).X;
                        command = gesture.Position.X < middle ? MenuInput::Left : MenuInput::Right;
                    }
                }
                break;
            }
        }
        return {};
    }

    void MenuPageScene::FrontEndUpdate(FrontEnd& frontEnd)
    {
        // The movie's Update takes input from its first frame until it is let go; once a
        // page is asked for, the front end moves on.
        const auto gesture = TakePointer();
        if (released || !frontEnd.GetRequested().empty())
        {
            return;
        }
        MenuInput command = frontEnd.Input;
        std::optional<std::size_t> shortcut;
        if (gesture && command == MenuInput::None && frontEnd.PageState == FrontEnd::RunningPage)
        {
            shortcut = PointAt(*gesture, command);
        }
        DispatchInput(frontEnd, command, selector && focus < rows.size() ? std::optional(focus) : std::nullopt, shortcut);
    }

    void MenuPageScene::DispatchInput(FrontEnd& frontEnd, MenuInput command, std::optional<std::size_t> row, std::optional<std::size_t> shortcut)
    {
        if (released || !frontEnd.GetRequested().empty())
        {
            return;
        }
        if (command == MenuInput::None && !shortcut)
        {
            HandleInput(frontEnd, command, shortcut);
            return;
        }
        MenuCommand press(frontEnd, *this, command, row, shortcut);
        auto& events = GetRuntime().GetEvents();
        events.Publish(press);
        if (press.Consumed || !frontEnd.GetRequested().empty() || HandleInput(frontEnd, command, shortcut))
        {
            return;
        }
        switch (command)
        {
        case MenuInput::Up:
            Move(-1);
            break;
        case MenuInput::Down:
            Move(1);
            break;
        case MenuInput::Confirm:
        case MenuInput::Back: {
            const bool back = command == MenuInput::Back;
            const bool accepted = back ? GoBack(frontEnd) : (rows.empty() || focus < rows.size()) && Confirm(frontEnd, focus);
            const auto sound = back ? FrontEnd::Sound::Back : FrontEnd::Sound::Proceed;
            Play(accepted ? sound : FrontEnd::Sound::Cancel);
            MenuActionFinished finished(press, accepted);
            events.Publish(finished);
            break;
        }
        default:
            break;
        }
    }

    bool MenuPageScene::Release()
    {
        // Let go before it opened, it is gone at once, as the front end has it.
        if (!openSounded || !PlaysOut(std::min(played, OpenedAt) / FrameMilliseconds, LastFrame + 1u))
        {
            return false;
        }
        released = true;
        played = interface::MenuTiming::HasAnimations() ? 0.f : ClosedAt;
        Play(black::FrontEnd::Sound::Collapse);
        return true;
    }

    bool MenuPageScene::IsPlayedOut() const
    {
        return released && played >= ClosedAt;
    }

    void MenuPageScene::Move(std::ptrdiff_t step, bool sound)
    {
        if (!selector)
        {
            const auto visible = GetRowsShown();
            if (visible && rows.size() > visible)
            {
                if (step > 0 && firstRow + visible < rows.size())
                {
                    focus = firstRow + visible;
                }
                else if (step < 0 && firstRow)
                {
                    focus = firstRow - 1;
                }
            }
            return;
        }
        if (focus >= rows.size())
            return;
        auto index = focus;
        for (std::size_t tried = 1; tried < rows.size(); ++tried)
        {
            index = (index + (step > 0 ? 1 : rows.size() - 1)) % rows.size();
            if (rows[index].Available)
            {
                SelectRow(index, sound);
                return;
            }
        }
    }

    void MenuPageScene::SelectRow(std::size_t index, bool sound)
    {
        if (index == focus)
        {
            return;
        }
        // ChangeFocusButton: the old button let go, the selector's Scan played, the selector
        // gliding from where it stands, the new button highlighted.
        if (sound)
        {
            Play(black::FrontEnd::Sound::Scroll);
        }
        focusedSeconds = 0.f;
        if (focus < rows.size() && rows[focus].Available)
            Unhighlight(rows[focus]);
        scanning = true;
        if (selectorFrom)
        {
            selectorFrom = selectorTop;
        }
        if (scrollFrom)
        {
            scrollFrom = scroll;
        }
        const auto previous = std::exchange(focus, index);
        Highlight(rows[focus]);
        if (sound)
        {
            MenuFocusChanged event(FrontEnd::Get()->GetPage(), *this, previous, focus);
            GetRuntime().GetEvents().Publish(event);
        }
    }

    void MenuPageScene::Highlight(Row& row) noexcept
    {
        // Past its 10th, it goes to the frame across from it there and plays.
        const float frame = std::floor(row.Frame) + 1.f;
        if (frame > HighlightFrame + 1.f)
        {
            row.Frame = 2.f * (HighlightFrame + 1.f) - frame;
            if (row.Frame >= HighlightFrame)
            {
                row.Frame = HighlightFrame;
                row.Playing = false;
                return;
            }
        }
        row.Playing = true;
    }

    void MenuPageScene::Unhighlight(Row& row) noexcept
    {
        // Before its 10th, it goes to the frame across from it there and plays.
        const float frame = std::floor(row.Frame) + 1.f;
        if (frame < HighlightFrame + 1.f)
        {
            row.Frame = 2.f * HighlightFrame + 1.f - frame;
        }
        row.Playing = true;
    }
}
