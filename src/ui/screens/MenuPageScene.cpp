#include <foundry/ui/screens/MenuPageScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/blueprints/ButtonPromptBlueprint.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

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
        using fixes::layout::FrontEnd;
        using fixes::layout::MenuInput;
        using namespace scene;

        // The movie lays Main out by hand, at frame 29, once open, and its TextAnim at its
        // last frame; the scene lays the same out in a column, where the ruler_ line 2 has
        // its content, from the prompts' glyphs' left, the rows indented so that their labels
        // start where the prompts' do, as the movie's do.
        // A left-aligned field's text starts 4 in from its bounds: Apt's FieldInset, then the
        // 2 the game's layout keeps at either side of the bounds.
        constexpr float FieldTextLeft = FieldInset.X + 2.f;
        // The page's margins down the stage: the logo at its top, the prompts at its foot.
        constexpr float PageTop = 36.f;
        constexpr float PageBottom = 12.f;

        // g_BLACK_Logo, of the front end's shared common movie (Common.bin): one shape,
        // 256 by 32, showing its image 21, BLACK_Logo.tif, the top eighth of common's only
        // texture page, mapped whole, its mesh at half intensity; Main has it at 0.75, its
        // top left a little in from the column, at its top. The in-game menus show Core's,
        // half the size, at 1.5: the same. Its letters start 20 into the image.
        constexpr std::string_view LogoMovie = "common";
        constexpr Point LogoSize = { 256.f, 32.f };
        constexpr float LogoScale = 0.75f;
        constexpr Rect LogoUV = { 0.f, 0.f, 1.f, 0.125f };
        constexpr float LogoLeft = 6.3f;
        constexpr float LogoLetters = 20.f;

        // The buttons' text fields, under the logo, 25 apart: size 15, ff6f917c, left
        // aligned, their text 4 in.
        constexpr float RowsBelowLogo = 67.f;
        // confirmwarning's &FE_CONFIRMTITLE, in the game's first font, size 30, right under
        // the logo, and &FE_CONFIRMMESSAGE, size 15, both white: each in its field, wrapped
        // across it, FieldInset in at either side. The title's field reaches down to the
        // message's, where the movie overlaps them; the message's to the rows.
        constexpr float TitleSize = 30.f;
        constexpr float BodySize = 15.f;
        constexpr Point MessageField = { 299.f, 86.8f };
        constexpr float RowSize = 15.f;
        constexpr Colour RowTint = shaded(0xFF6F917C);

        // Control_Prompt_SELECT_Ver and Control_Prompt_CONFIRM (corexbox), their labels,
        // $FE_SELECT and $FE_CONFIRM, size 15, white; the movies have them 28 apart, the
        // device's glyphs, larger than the movies', a little closer. The glyphs stand as the
        // footers had them: 20 across, 4 before the label.
        constexpr float PromptPitch = 22.f;
        constexpr float PromptSize = 15.f;

        // Each button's clip (BkMenuButton's movieClip, 19 frames). Its highlight, frames 1
        // to 10, scales it up to 1.1 around its row's left middle and takes its colour to
        // white: each frame multiplies by 1 - t and adds t times 254, t from 0 to 1; frames
        // 11 to 19 play it back.
        constexpr Point HighlightPivot = { 0.f, 0.5f };
        // Its 10th frame, where it stops highlighted (HighlightFrame, (19 + 1) / 2).
        constexpr float HighlightFrame = 9.f;
        constexpr float ClipFrames = 19.f;
        constexpr float HighlightScale = 0.1f;
        constexpr float HighlightAdd = 254.f / 255.f;

        // Main's ButtonSelector, common's Button_Selector_Animation, on the focused row
        // (LockSelectorPos): its box, open, 250 by 26, its bars 2 wide, its left line from
        // the ruler_ line 2's rail's back, its right running to the screen's edge. Laid
        // out on the row, centred down it, its box reaching a little left of the row to frame
        // the label.
        constexpr Point SelectorBox = { 250.f, 26.f };
        constexpr float SelectorBarWidth = 2.f;
        constexpr float SelectorInset = 5.f;

        // The box's height on rows of pitch: the movie's, or the row's where the rows stand
        // closer, so that the box and the rows' flashes keep within their row.
        constexpr float selectorHeight(float pitch) noexcept
        {
            return std::min(SelectorBox.Y, pitch);
        }

        // Above and below a row of pitch, what the selector's box takes past it.
        constexpr float selectorOver(float pitch) noexcept
        {
            return (pitch - selectorHeight(pitch)) / 2.f;
        }

        // Between the rows shown and the prompts, a row's height; the rows' view cuts them
        // there, and a little above their top, where the highlight scales the first.
        constexpr float ViewAbove = 2.f;

        // TextAnim plays from the page's first frame, on past Main's stop at 29. Each row
        // shows at once, the top one first and each next 3 frames after, with a flash over it
        // (the title menus' ch17, the options' ch25, alike, 10 frames): a white box where the
        // selector's would be on the row, flickering, then fading; it stops at its last
        // frame, which shows nothing.
        constexpr float RowsShownApart = 3.f;
        constexpr std::array<float, 10> StripOpacity = { 1.f, 0x4C / 255.f, 1.f, 0x4C / 255.f, 1.f, 1.f, 0xBF / 255.f, 0x7F / 255.f, 0x3F / 255.f, 0.f };

        // TextAnim's markers, a white dash 10 by 2 and one 2 by 10, trace what TextAnim
        // brings in, one key a frame, then flicker for 4 frames and are gone at the 5th. The
        // movie's paths, by frame, give only how far along each side a dash is: the interface
        // places them around the laid-out bounds, each dash's inner edge on theirs, as
        // MenuSweepAxis does.
        constexpr Point MarkerAcross = { 10.f, 2.f };
        constexpr std::array<float, 5> MarkersFlicker = { 0x4C / 255.f, 1.f, 0x4C / 255.f, 1.f, 0.f };
        constexpr std::array<Point, 35> TopMarkerPath = { { { 257.f, 0.f }, { 256.45f, 0.f }, { 254.85f, 0.f }, { 252.2f, 0.f }, { 248.5f, 0.f }, { 243.75f, 0.f }, { 237.9f, 0.f }, { 231.f, 0.f }, { 223.f, 0.f }, { 214.f, 0.f }, { 203.9f, 0.f }, { 192.75f, 0.f }, { 180.55f, 0.f }, { 167.25f, 0.f }, { 152.9f, 0.f }, { 137.5f, 0.f }, { 121.05f, 0.f }, { 103.55f, 0.f }, { 84.95f, 0.f }, { 65.3f, 0.f }, { 44.6f, 0.f }, { 22.85f, 0.f }, { 0.f, 0.f }, { 0.f, 0.0068f }, { 0.f, 0.0263f }, { 0.f, 0.0598f }, { 0.f, 0.106f }, { 0.f, 0.1654f }, { 0.f, 0.2383f }, { 0.f, 0.3244f }, { 0.f, 0.4236f }, { 0.f, 0.536f }, { 0.f, 0.662f }, { 0.f, 0.8011f }, { 0.f, 0.9533f } } };
        constexpr std::array<Point, 35> RightMarkerPath = { { { 261.2f, 0.0467f }, { 261.2f, 0.0506f }, { 261.2f, 0.0618f }, { 261.2f, 0.0803f }, { 261.2f, 0.1065f }, { 261.2f, 0.1396f }, { 261.2f, 0.1809f }, { 261.2f, 0.2291f }, { 261.2f, 0.285f }, { 261.2f, 0.3482f }, { 261.2f, 0.4193f }, { 261.2f, 0.4971f }, { 261.2f, 0.5832f }, { 261.2f, 0.6761f }, { 261.2f, 0.7768f }, { 261.2f, 0.8847f }, { 261.2f, 1.f }, { 260.4f, 1.f }, { 258.05f, 1.f }, { 254.1f, 1.f }, { 248.55f, 1.f }, { 241.45f, 1.f }, { 232.75f, 1.f }, { 222.5f, 1.f }, { 210.65f, 1.f }, { 197.2f, 1.f }, { 182.2f, 1.f }, { 165.6f, 1.f }, { 147.4f, 1.f }, { 127.65f, 1.f }, { 106.35f, 1.f }, { 83.4f, 1.f }, { 58.95f, 1.f }, { 32.85f, 1.f }, { 5.2f, 1.f } } };

        // optionsmenuxbox's (d37 and d39, frames 4 to 62): the first along a line under the
        // title, out to the right and back, then down the left; the second up the left, along
        // the top, over the title, down the right and back along the bottom. They trace the
        // title and the rows together, between the extremes of both paths.
        constexpr std::array<Point, 59> OptionsTopMarkerPath = { { { -12.2f, -118.6f }, { -11.6f, -118.6f }, { -9.6f, -118.6f }, { -6.3f, -118.6f }, { -1.7f, -118.6f }, { 4.2f, -118.6f }, { 11.5f, -118.6f }, { 20.1f, -118.6f }, { 30.f, -118.6f }, { 41.2f, -118.6f }, { 53.8f, -118.6f }, { 67.6f, -118.6f }, { 82.8f, -118.6f }, { 99.3f, -118.6f }, { 117.1f, -118.6f }, { 136.2f, -118.6f }, { 156.7f, -118.6f }, { 178.5f, -118.6f }, { 201.6f, -118.6f }, { 226.f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 251.8f, -118.6f }, { 217.9f, -118.6f }, { 186.1f, -118.6f }, { 156.6f, -118.6f }, { 129.2f, -118.6f }, { 104.1f, -118.6f }, { 81.2f, -118.6f }, { 60.3f, -118.6f }, { 41.8f, -118.6f }, { 25.4f, -118.6f }, { 11.1f, -118.6f }, { -0.9f, -118.6f }, { -10.8f, -118.6f }, { -18.4f, -118.6f }, { -23.9f, -118.6f }, { -27.1f, -118.6f }, { -28.2f, -118.6f }, { -28.2f, -117.8f }, { -28.2f, -115.2f }, { -28.2f, -110.9f }, { -28.2f, -104.9f }, { -28.2f, -97.2f }, { -28.2f, -87.8f }, { -28.2f, -76.7f }, { -28.1f, -63.9f }, { -28.1f, -49.3f }, { -28.1f, -33.1f }, { -28.1f, -15.1f }, { -28.f, 4.6f }, { -28.f, 25.9f }, { -28.f, 49.f } } };
        constexpr std::array<Point, 59> OptionsRightMarkerPath = { { { -20.9f, -128.1f }, { -20.8f, -130.6f }, { -20.5f, -138.1f }, { -20.2f, -150.8f }, { -19.7f, -168.2f }, { -2.2f, -168.2f }, { 15.1f, -168.2f }, { 32.6f, -168.2f }, { 50.f, -168.2f }, { 67.4f, -168.2f }, { 84.8f, -168.2f }, { 102.3f, -168.2f }, { 119.8f, -168.1f }, { 137.1f, -168.1f }, { 154.6f, -168.1f }, { 172.f, -168.1f }, { 189.4f, -168.1f }, { 206.9f, -168.1f }, { 224.3f, -168.1f }, { 241.7f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -168.1f }, { 259.1f, -166.8f }, { 259.1f, -162.8f }, { 259.1f, -156.1f }, { 259.1f, -146.8f }, { 259.1f, -134.8f }, { 259.1f, -120.1f }, { 259.1f, -102.8f }, { 259.1f, -82.7f }, { 259.1f, -60.f }, { 259.1f, -34.7f }, { 259.1f, -6.7f }, { 259.1f, 24.f }, { 259.1f, 57.5f }, { 258.2f, 57.5f }, { 255.4f, 57.5f }, { 250.6f, 57.5f }, { 243.9f, 57.5f }, { 235.2f, 57.5f }, { 224.8f, 57.5f }, { 212.4f, 57.5f }, { 198.f, 57.5f }, { 181.8f, 57.6f }, { 163.6f, 57.7f }, { 143.6f, 57.7f }, { 121.6f, 57.7f }, { 97.7f, 57.8f }, { 71.8f, 57.8f }, { 44.2f, 57.9f }, { 14.6f, 58.f }, { -17.f, 58.f } } };

        // A TextAnim's timeline: its frames; when the top row shows; when the title shows,
        // its flash with it; when the markers start, and their paths, as long as each other;
        // and whether the markers run between both paths' extremes, as the options' do around
        // one box, or each between its own.
        struct TextAnimTimeline
        {
            float Frames;
            float RowsShownAt;
            float TitleShownAt;
            float MarkersFrom;
            std::array<std::span<const Point>, 2> Markers;
            bool SharedExtremes;
        };

        // The title menus' (blacktitlemenu's d13 and d15, ch15): no title; the markers trace
        // the rows from frame 23: the first along their top, from the right, then down their
        // left; the second down their right, then along their bottom, from the right.
        constexpr TextAnimTimeline TitleMenuText = { 95.f, 43.f, 0.f, 23.f, { TopMarkerPath, RightMarkerPath }, false };
        constexpr TextAnimTimeline OptionsText = { 99.f, 46.f, 11.f, 4.f, { OptionsTopMarkerPath, OptionsRightMarkerPath }, true };

        const TextAnimTimeline* timeline(MenuTextAnim anim) noexcept;

        // How many frames the TextAnim plays; none without one.
        float textFrames(MenuTextAnim anim) noexcept
        {
            const TextAnimTimeline* const text = timeline(anim);
            return text ? text->Frames : 0.f;
        }

        const TextAnimTimeline* timeline(MenuTextAnim anim) noexcept
        {
            switch (anim)
            {
            case MenuTextAnim::TitleMenu:
                return &TitleMenuText;
            case MenuTextAnim::Options:
                return &OptionsText;
            default:
                return nullptr;
            }
        }

        // The options' title flash (ch24, 21 frames), which TextAnim places over the title as
        // it shows it: across the title's field, as high as its line and a little over it, a
        // white box (ch23, 300 by 32 in the movie) fades in over frames 6 to 10, blinks off,
        // on and off, then fades out by 20; over frames 0 to 10, five white squares (common's
        // Square, 8 across and the box's height) sweep across it, each a frame after the
        // last, faint at first, widening to 4 times as they slow, and are gone at 11. Their
        // keys give where each square's centre is, along the box as the clip has it, its
        // width's scale and its opacity, held between frames.
        constexpr float TitleFlashFrames = 21.f;
        constexpr float TitleFlashHeight = 32.f;
        // The box reaches this far above the title's text.
        constexpr float TitleFlashOver = 5.f;
        constexpr float FlashSquareWidth = 8.f;
        // The box's left and right in the clip, along which the squares' keys run.
        constexpr float FlashBoxFrom = -0.6f;
        constexpr float FlashBoxTo = 299.4f;
        constexpr std::array<float, 21> FlashBoxOpacity = { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0x0E / 255.f, 0x3D / 255.f, 0x89 / 255.f, 0xF5 / 255.f, 0.f, 1.f, 0.f, 0xB2 / 255.f, 0x94 / 255.f, 0x76 / 255.f, 0x59 / 255.f, 0x3B / 255.f, 0x1D / 255.f, 0.f };

        struct FlashSquare
        {
            float Across, Width, Opacity;
        };

        constexpr std::array<std::array<FlashSquare, 5>, 11> FlashSquares = { {
            { { { 1.3f, 1.f, 1.f }, { 0.f, 1.f, 0.f }, { 0.f, 1.f, 0.f }, { 0.f, 1.f, 0.f }, { 0.f, 1.f, 0.f } } },
            { { { 54.9f, 1.57f, 1.f }, { 7.3f, 1.f, 0xB2 / 255.f }, { 0.f, 1.f, 0.f }, { 0.f, 1.f, 0.f }, { 0.f, 1.f, 0.f } } },
            { { { 102.8f, 2.08f, 1.f }, { 58.5f, 1.63f, 1.f }, { 21.3f, 1.f, 0x7F / 255.f }, { 0.f, 1.f, 0.f }, { 0.f, 1.f, 0.f } } },
            { { { 145.1f, 2.53f, 1.f }, { 103.7f, 2.185f, 1.f }, { 67.7f, 1.703f, 1.f }, { 32.3f, 1.f, 0x4C / 255.f }, { 0.f, 1.f, 0.f } } },
            { { { 181.8f, 2.92f, 1.f }, { 142.9f, 2.667f, 1.f }, { 107.9f, 2.312f, 1.f }, { 73.4f, 1.796f, 1.f }, { 42.3f, 1.f, 0x19 / 255.f } } },
            { { { 212.9f, 3.25f, 1.f }, { 176.f, 3.074f, 1.f }, { 141.9f, 2.828f, 1.f }, { 108.2f, 2.469f, 1.f }, { 76.8f, 1.917f, 1.f } } },
            { { { 238.2f, 3.52f, 1.f }, { 203.1f, 3.407f, 1.f }, { 169.9f, 3.25f, 1.f }, { 136.7f, 3.02f, 1.f }, { 105.1f, 2.667f, 1.f } } },
            { { { 257.9f, 3.73f, 1.f }, { 224.2f, 3.667f, 1.f }, { 191.4f, 3.578f, 1.f }, { 158.9f, 3.449f, 1.f }, { 127.1f, 3.25f, 1.f } } },
            { { { 272.f, 3.88f, 1.f }, { 239.2f, 3.852f, 1.f }, { 206.9f, 3.812f, 1.f }, { 174.6f, 3.755f, 1.f }, { 142.8f, 3.667f, 1.f } } },
            { { { 280.5f, 3.97f, 1.f }, { 248.3f, 3.963f, 1.f }, { 216.2f, 3.953f, 1.f }, { 184.1f, 3.939f, 1.f }, { 152.1f, 3.917f, 1.f } } },
            { { { 283.3f, 4.f, 1.f }, { 251.3f, 4.f, 1.f }, { 219.3f, 4.f, 1.f }, { 187.3f, 4.f, 1.f }, { 155.3f, 4.f, 1.f } } },
        } };

        // A held key's value at frame: its own, until the next.
        template <std::size_t Extent>
        float heldAt(const std::array<float, Extent>& keys, float frame) noexcept
        {
            return keys[std::min(static_cast<std::size_t>(std::max(frame, 0.f)), Extent - 1)];
        }

        // Main's rulers, its left one (d1: FEMain's Rolling number& bar, InGameOn's
        // Ruler_Line1) and its ruler_ line 2, where its frames put them, each key held until
        // the next: in from the right over frames 0 to 11, held until 20, parted to the left
        // by 29, where they rest open; let go, back off to the right by 39. At rest, each stands on its own side of the window between
        // their rails, through which the film shows as it is; their curtains hang out to
        // either side, under the rest. The window runs between the rails' edges that face
        // it, the rulers at its sides, their points as far down as Main has them; they move
        // from there.
        struct RulerKey
        {
            std::uint16_t Frame;
            Point RollingBar, Line;
        };

        // FEMain's Main.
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
        // InGameOn's Main (confirmwarning's): its rulers level throughout.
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
        // optionsmenuxbox's Main: nearly InGameOn's, a little higher.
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
        // Each Main's key at its frame 29.
        constexpr std::size_t RestKey = 20;
        static_assert(FrontEndRulerKeys[RestKey].Frame == 29 && InGameRulerKeys[RestKey].Frame == 29 && OptionsRulerKeys[RestKey].Frame == 29);

        std::span<const RulerKey> rulerKeys(MenuRulers rulers) noexcept
        {
            switch (rulers)
            {
            case MenuRulers::InGame:
                return InGameRulerKeys;
            case MenuRulers::Options:
                return OptionsRulerKeys;
            default:
                return FrontEndRulerKeys;
            }
        }

        // The movie's frame.
        constexpr float FrameMilliseconds = 33.f;
        // SNDOpen plays its sound 9 frames after PagePrepare starts it (gotoAndPlay(2), the
        // sound on frame 10).
        constexpr float OpenSoundAt = 9.f * FrameMilliseconds;
        // Main stops open at its frame 29; let go, it plays on to its last, 39, where Update
        // says it has gone (FERelease 1).
        constexpr std::uint16_t OpenFrame = 29;
        constexpr std::uint16_t LastFrame = 39;
        constexpr float OpenedAt = OpenFrame * FrameMilliseconds;
        constexpr float ClosedAt = (LastFrame - OpenFrame) * FrameMilliseconds;

        // How far a clip's frame has it highlighted, from 0 to 1.
        float highlightOf(float frame) noexcept
        {
            return frame <= HighlightFrame ? frame / HighlightFrame : std::max((ClipFrames - 1.f - frame) / HighlightFrame, 0.f);
        }
    }

    MenuPageScene::MenuPageScene(const MenuPageDesign& design) :
        m_Focus(design.Rows.empty() ? 0 : std::min(design.Focus, design.Rows.size() - 1)),
        m_RowPitch(design.RowPitch),
        m_TextAnim(design.TextAnim),
        m_RulerMotion(design.Rulers),
        m_MarkersTraceTitle(design.MarkersTraceTitle)
    {
        const float over = selectorOver(m_RowPitch);
        NodeTree& tree = nodes();
        const NodeID scaled = tree.create(tree.root(), "interface");
        tree.add<CanvasScaler>(scaled, CanvasScaler{ .Reference = Stage });
        // From the bottom, as Main has them: the rulers, on the stage, and the page.
        const NodeID rulersStage = box(tree, scaled, "rulers-stage", Stage);
        tree.editLayout(rulersStage).Align = { 0.5f, 0.5f };

        // Under the rest, their curtains with them.
        const RulerBlueprint left = ruler(design.LeftRuler);
        const RulerBlueprint lineRuler = ruler(RulerType::Line);
        const RulerKey& rest = rulerKeys(m_RulerMotion)[RestKey];
        const float windowLeft = rest.RollingBar.X + left.railEdge();
        const NodeID window = tree.create(rulersStage, "rulers");
        Layout& windowLayout = tree.editLayout(window);
        windowLayout.Width = Length::fixed(rest.Line.X + lineRuler.railEdge() - windowLeft);
        windowLayout.Margin.Left = windowLeft;
        for (const auto& [blueprint, at, side] : { std::tuple{ left, rest.RollingBar, 0.f }, std::tuple{ lineRuler, rest.Line, 1.f } })
        {
            const NodeID holder = tree.create(window, "ruler");
            Layout& holderLayout = tree.editLayout(holder);
            holderLayout.Width = Length::fixed(0.f);
            holderLayout.Height = Length::fixed(0.f);
            holderLayout.Align = { side, 0.f };
            holderLayout.Margin.Top = at.Y;
            blueprint.construct(tree, holder);
            m_Rulers[static_cast<std::size_t>(side)] = { holder, -blueprint.railEdge() };
        }
        // From the ruler_ line 2's rail's back, as it carries it in and out, to the screen's
        // right edge, as high as the stage: the page, its column where the ruler has its
        // content (RulerBlueprint::ContentInset). In it,
        // the menu, the logo with the rows under it, from the top, growing down, and the
        // prompts, from the bottom, growing up. The rows show as many as fit above the
        // prompts, scrolling to the focus.
        const float pageEdge = rest.Line.X + lineRuler.railBack();
        const NodeID right = tree.create(scaled, "right-of-centre");
        Layout& rightLayout = tree.editLayout(right);
        rightLayout.Width = Length::fraction(0.5f);
        rightLayout.Height = Length::fixed(Stage.Y);
        rightLayout.Align = { 1.f, 0.5f };
        m_Page = tree.create(right, "page");
        Layout& pageLayout = tree.editLayout(m_Page);
        pageLayout.Margin.Left = pageEdge - Stage.X / 2.f;
        pageLayout.Padding = { lineRuler.ContentInset, PageTop, 0.f, PageBottom };
        tree.add<Stack>(m_Page, Stack{});

        // The menu, and over it the markers that trace it as it comes in, which start where
        // it does.
        const NodeID framed = tree.create(m_Page, "menu-frame");
        const NodeID menu = tree.create(framed, "menu");
        tree.add<Stack>(menu, Stack{});
        // The logo, the title and the text, each under the last, the rows under them.
        const ButtonPromptBlueprint select = ButtonPromptBlueprint::select({});
        const float labels = select.Slot + select.Gap;
        float rowsGap = 0.f;
        if (design.Logo)
        {
            const NodeID logoNode = box(tree, menu, "logo", LogoSize * LogoScale);
            // A little in from the column; over a title, its letters where the title's start.
            tree.editLayout(logoNode).Margin.Left = design.Title ? FieldTextLeft - LogoLetters * LogoScale : LogoLeft;
            if (const bjit::Address logo = texturePage(LogoMovie, 0); logo != 0)
            {
                tree.add<Image>(logoNode, Image{ .ID = logo, .UV = LogoUV, .Tint = Shaded });
            }
            else
            {
                Logger::warn("ui: menu page: {} texture not loaded", LogoMovie);
            }
            rowsGap = RowsBelowLogo;
        }
        // The title's field from the column, as the prompts' glyphs, reaching down to the
        // text's; the text's where the rows' labels and the prompts' start, the rows right
        // under it. Each field holds its text, FieldInset in, wrapped across it.
        for (const auto& [shown, name, size, big, left, field] : { std::tuple{ &design.Title, "title", TitleSize, true, 0.f, design.TitleField }, std::tuple{ &design.Body, "body", BodySize, false, labels - FieldTextLeft, MessageField } })
        {
            if (!*shown)
            {
                continue;
            }
            const NodeID fieldNode = tree.create(menu, name);
            Layout& fieldLayout = tree.editLayout(fieldNode);
            fieldLayout.Width = Length::fixed(field.X);
            fieldLayout.Height = Length::fixed(field.Y);
            fieldLayout.Margin.Left = left;
            const NodeID text = tree.create(fieldNode, "text");
            Layout& textLayout = tree.editLayout(text);
            textLayout.Width = Length::fit();
            textLayout.Height = Length::fit();
            textLayout.Margin = { FieldTextLeft, FieldInset.Y, 0.f, 0.f };
            tree.add<Text>(text, Text{ .Size = size, .Tint = Shaded, .WrapWidth = field.X - 2.f * FieldInset.X });
            addLabel(text, **shown, big);
            rowsGap = 0.f;
            if (!big)
            {
                continue;
            }
            m_Title = text;
            // Its flash, across the field, over the title's line: the box, and the squares
            // that sweep along it.
            m_TitleFlash = tree.create(fieldNode, "flash");
            Layout& flashLayout = tree.editLayout(m_TitleFlash);
            flashLayout.Height = Length::fixed(TitleFlashHeight);
            flashLayout.Margin.Top = FieldInset.Y - TitleFlashOver;
            tree.editTransform(m_TitleFlash).Visible = false;
            m_FlashBox = tree.create(m_TitleFlash, "box");
            tree.add<Fill>(m_FlashBox, Fill{ .Tint = Shaded });
            for (NodeID& square : m_FlashSquares)
            {
                square = tree.create(m_TitleFlash, "square");
                tree.editLayout(square).Width = Length::fixed(FlashSquareWidth);
                tree.add<Fill>(square, Fill{ .Tint = Shaded });
                tree.editTransform(square).Pivot = { 0.5f, 0.5f };
            }
        }

        // The rows' labels start where the prompts' do.
        m_RowsView = tree.create(menu, "rows-view");
        Layout& viewLayout = tree.editLayout(m_RowsView);
        const float rowsIndent = select.Slot + select.Gap - FieldTextLeft;
        viewLayout.Margin = { rowsIndent, rowsGap, 0.f, m_RowPitch };
        // What scrolls: the selector, and over it the rows.
        m_RowsNode = tree.create(m_RowsView, "rows");
        // On the focused row, the selector: from the page's edge, the ruler's rail's back,
        // where its left line starts, to the screen's edge.
        m_Selector = tree.create(m_RowsNode, "selector");
        Layout& selectorLayout = tree.editLayout(m_Selector);
        selectorLayout.Height = Length::fixed(selectorHeight(m_RowPitch));
        const float rowsLeft = lineRuler.ContentInset + rowsIndent;
        selectorLayout.Margin = { -rowsLeft, over, 0.f, 0.f };
        tree.add<ButtonSelector>(m_Selector, ButtonSelector{ .Movie = ButtonSelector::Clip::Menu, .Frame = 0.f, .Lines = Shaded, .BoxWidth = SelectorBox.X, .BoxLeft = rowsLeft - SelectorInset, .BarWidth = SelectorBarWidth });
        m_RowList = tree.create(m_RowsNode, "row-list");
        Layout& listLayout = tree.editLayout(m_RowList);
        listLayout.Height = Length::fit();
        tree.add<Stack>(m_RowList, Stack{});
        // Each row across the rows: its clip, the label, which its highlight scales, and over
        // it, unscaled, its flash, where the selector's box would be on it.
        for (const MenuLabel& label : design.Rows)
        {
            const NodeID row = tree.create(m_RowList, "row");
            tree.editLayout(row).Height = Length::fixed(m_RowPitch);
            const NodeID clip = tree.create(row, "clip");
            tree.editLayout(clip).Width = Length::fit();
            tree.editTransform(clip).Pivot = HighlightPivot;
            const NodeID text = tree.create(clip, "label");
            Layout& textLayout = tree.editLayout(text);
            textLayout.Width = Length::fit();
            textLayout.Height = Length::fit();
            textLayout.Margin.Left = FieldTextLeft;
            textLayout.Align.Y = 0.5f;
            // By its capitals, centred down the row, as the selector and flash are.
            tree.add<Text>(text, Text{ .Size = RowSize, .Tint = RowTint, .Capitals = true });
            addLabel(text, label);
            const NodeID strip = tree.create(row, "flash");
            Layout& stripLayout = tree.editLayout(strip);
            stripLayout.Width = Length::fixed(SelectorBox.X);
            stripLayout.Margin = { -SelectorInset, over, 0.f, over };
            tree.add<Fill>(strip, Fill{ .Tint = Shaded });
            tree.editTransform(strip).Opacity = 0.f;
            m_Rows.push_back({ .Node = row, .Clip = clip, .Strip = strip });
        }
        // The movie's PagePrepare focuses its first (SetFocusButton): highlighted, the
        // selector on it.
        if (!m_Rows.empty())
        {
            highlight(m_Rows[m_Focus]);
        }

        // The markers, over the menu, from its top left.
        m_Markers = tree.create(framed, "markers");
        Layout& markersLayout = tree.editLayout(m_Markers);
        markersLayout.Width = Length::fixed(0.f);
        markersLayout.Height = Length::fixed(0.f);
        const TextAnimTimeline* const text = timeline(m_TextAnim);
        for (std::size_t index = 0; index < m_MarkerNodes.size(); index++)
        {
            const Point size = index == 0 ? MarkerAcross : Point{ MarkerAcross.Y, MarkerAcross.X };
            m_MarkerNodes[index] = box(tree, m_Markers, "marker", size);
            tree.add<Fill>(m_MarkerNodes[index], Fill{ .Tint = Shaded });
            tree.editTransform(m_MarkerNodes[index]).Visible = false;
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
            const auto [left, right] = extremes(&Point::X);
            const auto [top, bottom] = extremes(&Point::Y);
            m_Sweeps[index][0].measure(path, &Point::X, left, right);
            m_Sweeps[index][1].measure(path, &Point::Y, top, bottom);
        }

        const NodeID prompts = tree.create(m_Page, "prompts");
        Layout& promptsLayout = tree.editLayout(prompts);
        promptsLayout.Width = Length::fit();
        promptsLayout.Height = Length::fit();
        tree.add<Stack>(prompts, Stack{ .Spacing = PromptPitch - select.Glyph.Y });
        for (const MenuPrompt& shown : design.Prompts)
        {
            ButtonPromptBlueprint prompt = shown.Button;
            prompt.Size = PromptSize;
            prompt.Tint = Shaded;
            const NodeID made = prompt.construct(tree, prompts);
            addLabel(tree.find(made, "label"), shown.Label);
        }
        setFont();
        showRulers();
        showRows();
        showMarkers();
        showTitle();
    }

    void MenuPageScene::addLabel(NodeID node, const MenuLabel& label, bool big)
    {
        Label added = { .Node = node, .From = label.From, .Key = {}, .Game = {}, .Revision = {}, .Big = big };
        if (label.From == MenuLabel::Source::GameString)
        {
            // Without its "$".
            const std::string_view name = std::string_view(label.Value).substr(label.Value.starts_with('$') ? 1 : 0);
            added.Game = label.Value.empty() ? GameStringText(node, label.ID) : GameStringText(node, name);
        }
        else if (label.From == MenuLabel::Source::Text)
        {
            added.Key = label.Value;
        }
        else if (Text* const text = nodes().edit<Text>(node))
        {
            text->Value = label.Value;
        }
        m_Labels.push_back(std::move(added));
        refreshLabels();
    }

    void MenuPageScene::refreshLabels()
    {
        const I18n& texts = runtime().texts();
        for (Label& label : m_Labels)
        {
            if (label.From == MenuLabel::Source::GameString)
            {
                label.Game.refresh(nodes());
            }
            else if (label.From == MenuLabel::Source::Text && label.Revision != texts.revision())
            {
                label.Revision = texts.revision();
                if (Text* const text = nodes().edit<Text>(label.Node))
                {
                    text->Value = texts.text({}, label.Key);
                }
            }
        }
    }

    void MenuPageScene::showRulers()
    {
        // Main's frame on the movie's clock, drawn between frames: before the page runs, its
        // first; open, its frame 29; let go, its closing's.
        const float played = std::max(m_Played, 0.f) / FrameMilliseconds;
        const float frame = m_Released ? std::min(OpenFrame + played, static_cast<float>(LastFrame)) : std::min(played, static_cast<float>(OpenFrame));
        const float whole = std::floor(frame);
        const std::span<const RulerKey> keys = rulerKeys(m_RulerMotion);
        const RulerKey& rest = keys[RestKey];
        const RulerKey& from = heldKey(keys, static_cast<std::uint32_t>(whole));
        const RulerKey& to = heldKey(keys, static_cast<std::uint32_t>(whole) + 1);
        const float u = frame - whole;
        const std::array<Point, 2> moved = { from.RollingBar + (to.RollingBar - from.RollingBar) * u - rest.RollingBar, from.Line + (to.Line - from.Line) * u - rest.Line };
        NodeTree& tree = nodes();
        for (std::size_t index = 0; index < m_Rulers.size(); index++)
        {
            const Point translation = { m_Rulers[index].Across + moved[index].X, moved[index].Y };
            if (tree.transform(m_Rulers[index].Holder).Translation != translation)
            {
                tree.editTransform(m_Rulers[index].Holder).Translation = translation;
            }
        }
        // Main moves the logo, TextAnim and the prompts across with the ruler_ line 2, each
        // within a few units of it.
        const Point carried = { moved[1].X, 0.f };
        if (tree.transform(m_Page).Translation != carried)
        {
            tree.editTransform(m_Page).Translation = carried;
        }
    }

    void MenuPageScene::advance(float frames)
    {
        for (Row& row : m_Rows)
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
        if (m_Scanning)
        {
            // Past its last frame, it is back on its first, which stops it.
            m_Scan += frames;
            if (m_Scan >= ButtonSelector::ScanFrames + 1.f)
            {
                m_Scan = 0.f;
                m_Scanning = false;
            }
        }
    }

    std::size_t MenuPageScene::rowsShown() const
    {
        const float height = nodes().slot(m_RowsView).Height;
        return std::min(m_Rows.size(), std::max<std::size_t>(static_cast<std::size_t>(std::floor(height / m_RowPitch)), 1));
    }

    void MenuPageScene::showRows()
    {
        NodeTree& tree = nodes();
        // Scrolled so that the focus shows, a row at a time, once laid out.
        if (!m_Rows.empty() && tree.slot(m_RowsView).Height > 0.f)
        {
            const std::size_t shown = rowsShown();
            if (m_Focus < m_FirstRow)
            {
                m_FirstRow = m_Focus;
            }
            else if (m_Focus >= m_FirstRow + shown)
            {
                m_FirstRow = m_Focus + 1 - shown;
            }
            m_FirstRow = std::min(m_FirstRow, m_Rows.size() - shown);
            // Across, all the page has and the selector's left line past it; down, the rows
            // that show whole, the highlight's growth and the selector's box over them.
            const Rect& view = tree.slot(m_RowsView);
            const std::optional<Rect> clip = Rect{ -Stage.X, -ViewAbove, view.Width + 2.f * Stage.X, static_cast<float>(shown) * m_RowPitch + 2.f * ViewAbove };
            if (tree.transform(m_RowsView).Clip != clip)
            {
                tree.editTransform(m_RowsView).Clip = clip;
            }
            // Gliding to it with the selector, as the focused row highlights.
            const float target = -static_cast<float>(m_FirstRow) * m_RowPitch;
            const float progress = glide();
            if (!m_ScrollFrom || progress >= 1.f)
            {
                m_ScrollFrom = target;
            }
            m_Scroll = *m_ScrollFrom + (target - *m_ScrollFrom) * progress;
            const Point scrolled = { 0.f, m_Scroll };
            if (tree.transform(m_RowsNode).Translation != scrolled)
            {
                tree.editTransform(m_RowsNode).Translation = scrolled;
            }
        }

        for (std::size_t index = 0; index < m_Rows.size(); index++)
        {
            const Row& row = m_Rows[index];
            // TextAnim shows it at once, at its frame, its flash over it.
            const TextAnimTimeline* const text = timeline(m_TextAnim);
            const float since = text ? m_TextFrame - (text->RowsShownAt + RowsShownApart * static_cast<float>(index)) : static_cast<float>(StripOpacity.size());
            const float highlighted = highlightOf(row.Frame);
            Transform transform = tree.transform(row.Clip);
            transform.Opacity = since >= 0.f ? 1.f : 0.f;
            transform.Scale = { 1.f + HighlightScale * highlighted, 1.f + HighlightScale * highlighted };
            // Apt adds to the colours it draws at half intensity.
            const float add = HighlightAdd * highlighted * Shaded[0];
            transform.Colour = { .Multiply = { 1.f - highlighted, 1.f - highlighted, 1.f - highlighted }, .Add = { add, add, add } };
            if (tree.transform(row.Clip) != transform)
            {
                tree.editTransform(row.Clip) = transform;
            }
            const float flash = since >= 0.f ? heldAt(StripOpacity, since) : 0.f;
            if (tree.transform(row.Strip).Opacity != flash)
            {
                tree.editTransform(row.Strip).Opacity = flash;
            }
        }
    }

    void MenuPageScene::showMarkers()
    {
        NodeTree& tree = nodes();
        const TextAnimTimeline* const text = timeline(m_TextAnim);
        const float frame = text ? m_TextFrame - text->MarkersFrom : -1.f;
        const auto keys = text ? static_cast<float>(text->Markers[0].size()) : 0.f;
        const bool shown = text && frame >= 0.f && frame < keys + static_cast<float>(MarkersFlicker.size()) - 1.f && !m_Rows.empty() && tree.slot(m_RowsView).Height > 0.f;
        for (const NodeID marker : m_MarkerNodes)
        {
            if (tree.transform(marker).Visible != shown)
            {
                tree.editTransform(marker).Visible = shown;
            }
        }
        if (!shown)
        {
            return;
        }
        // Around the flashes of the rows that show, as the view has them, in the menu's
        // units, which the markers' node starts at; where they trace the title too, from the
        // top of its flash, as wide as either.
        const Point rows = tree.slot(m_RowsView).origin() + tree.slot(m_RowsNode).origin() + tree.transform(m_RowsNode).Translation + tree.slot(m_RowList).origin();
        const std::size_t last = m_FirstRow + rowsShown() - 1;
        const Rect first = tree.slot(m_Rows[m_FirstRow].Strip);
        const Rect end = tree.slot(m_Rows[last].Strip);
        Point top = rows + tree.slot(m_Rows[m_FirstRow].Node).origin() + first.origin();
        Point bottom = rows + tree.slot(m_Rows[last].Node).origin() + end.origin() + end.size();
        if (m_MarkersTraceTitle && m_TitleFlash)
        {
            const NodeID field = tree.parent(m_TitleFlash);
            const Rect flash = tree.slot(m_TitleFlash);
            const Point flashTop = tree.slot(field).origin() + flash.origin();
            top = { std::min(top.X, flashTop.X), flashTop.Y };
            bottom.X = std::max(bottom.X, flashTop.X + flash.Width);
        }
        const float opacity = frame < keys ? 1.f : heldAt(MarkersFlicker, frame - keys);
        const float whole = std::min(std::floor(frame), keys - 1.f);
        const float u = std::min(frame - whole, 1.f);
        const auto index = static_cast<std::size_t>(whole);
        const std::size_t next = std::min(index + 1, text->Markers[0].size() - 1);
        for (std::size_t marker = 0; marker < m_MarkerNodes.size(); marker++)
        {
            const std::span<const Point> path = text->Markers[marker];
            const auto& [across, down] = m_Sweeps[marker];
            const Point size = tree.slot(m_MarkerNodes[marker]).size();
            const auto place = [&](std::size_t at)
            {
                return Point{ across.place(at, path[at].X, top.X, bottom.X, 0.f, size.X), down.place(at, path[at].Y, top.Y, bottom.Y, 0.f, size.Y) };
            };
            const Point from = place(index);
            Transform transform = tree.transform(m_MarkerNodes[marker]);
            transform.Translation = from + (place(next) - from) * u;
            transform.Opacity = opacity;
            if (tree.transform(m_MarkerNodes[marker]) != transform)
            {
                tree.editTransform(m_MarkerNodes[marker]) = transform;
            }
        }
    }

    void MenuPageScene::showTitle()
    {
        if (!m_Title)
        {
            return;
        }
        NodeTree& tree = nodes();
        // TextAnim shows it at its frame, and plays its flash over it from there.
        const TextAnimTimeline* const text = timeline(m_TextAnim);
        const float since = text ? m_TextFrame - text->TitleShownAt : TitleFlashFrames;
        const float opacity = since >= 0.f ? 1.f : 0.f;
        if (tree.transform(m_Title).Opacity != opacity)
        {
            tree.editTransform(m_Title).Opacity = opacity;
        }
        const bool flashing = since >= 0.f && since < TitleFlashFrames && tree.slot(m_TitleFlash).Width > 0.f;
        if (tree.transform(m_TitleFlash).Visible != flashing)
        {
            tree.editTransform(m_TitleFlash).Visible = flashing;
        }
        if (!flashing)
        {
            return;
        }
        const float box = heldAt(FlashBoxOpacity, since);
        if (tree.transform(m_FlashBox).Opacity != box)
        {
            tree.editTransform(m_FlashBox).Opacity = box;
        }
        // The squares along the flash, as the clip has them along its box, gone past their
        // last key.
        const float width = tree.slot(m_TitleFlash).Width;
        const float whole = std::floor(since);
        const auto index = static_cast<std::size_t>(whole);
        const float u = since - whole;
        for (std::size_t square = 0; square < m_FlashSquares.size(); square++)
        {
            Transform transform = tree.transform(m_FlashSquares[square]);
            if (index >= FlashSquares.size())
            {
                transform.Opacity = 0.f;
            }
            else
            {
                const FlashSquare& from = FlashSquares[index][square];
                const FlashSquare& to = FlashSquares[std::min(index + 1, FlashSquares.size() - 1)][square];
                // Moving on toward the next key only once shown.
                const float toward = to.Opacity > 0.f && from.Opacity > 0.f ? u : 0.f;
                const float centre = (from.Across + (to.Across - from.Across) * toward - FlashBoxFrom) / (FlashBoxTo - FlashBoxFrom) * width;
                const float scale = from.Width + (to.Width - from.Width) * toward;
                transform.Translation = { centre - FlashSquareWidth / 2.f, 0.f };
                transform.Scale = { scale, 1.f };
                transform.Opacity = from.Opacity;
            }
            if (tree.transform(m_FlashSquares[square]) != transform)
            {
                tree.editTransform(m_FlashSquares[square]) = transform;
            }
        }
    }

    void MenuPageScene::showSelector()
    {
        NodeTree& tree = nodes();
        // Main's frame 29 plays it, from its next frame, until it stops open; Main's frame 30,
        // as the page is let go, sends it to its 11th, which shows nothing.
        float frame = 0.f;
        if (!m_Released && !m_Rows.empty())
        {
            frame = std::clamp((m_Played - OpenedAt) / FrameMilliseconds, 0.f, ButtonSelector::OpenFrame);
        }
        if (const ButtonSelector* const selector = std::as_const(tree).get<ButtonSelector>(m_Selector); selector && (selector->Frame != frame || selector->Scan != m_Scan))
        {
            ButtonSelector* const edited = tree.edit<ButtonSelector>(m_Selector);
            edited->Frame = frame;
            edited->Scan = m_Scan;
        }
        // Not until the rows are laid out.
        if (m_Rows.empty() || nodes().slot(m_RowsView).Height <= 0.f)
        {
            return;
        }

        // Down the rows, gliding to the focused one as its clip highlights, by its frame over
        // its 10th (InterpSelector), and on it once it is (LockSelectorPos).
        const float target = tree.slot(m_RowList).Y + tree.slot(m_Rows[m_Focus].Node).Y;
        const float progress = glide();
        if (!m_SelectorFrom || progress >= 1.f)
        {
            m_SelectorFrom = target;
        }
        m_SelectorTop = *m_SelectorFrom + (target - *m_SelectorFrom) * progress;
        const Point translation = { 0.f, m_SelectorTop };
        if (tree.transform(m_Selector).Translation != translation)
        {
            tree.editTransform(m_Selector).Translation = translation;
        }
    }

    float MenuPageScene::glide() const noexcept
    {
        const Row& focused = m_Rows[m_Focus];
        return focused.Playing && focused.Frame < HighlightFrame ? std::min((focused.Frame + 1.f) / (HighlightFrame + 1.f), 1.f) : 1.f;
    }

    bool MenuPageScene::setFont()
    {
        const GPointer<const Font> font = menuFont();
        const GPointer<const Font> big = bigFont();
        if (!font || !big)
        {
            return false;
        }
        for (const Label& label : m_Labels)
        {
            if (Text* const text = nodes().edit<Text>(label.Node))
            {
                text->Font = (label.Big ? big : font).address();
            }
        }
        m_HasFont = true;
        return true;
    }

    void MenuPageScene::prepare(FrontEnd&)
    {
        m_Played = 0.f;
        m_TextFrame = 0.f;
        if (!interface::MenuTiming::animations())
        {
            // Run through at once, its sounds with it.
            m_Played = OpenedAt;
            m_TextFrame = textFrames(m_TextAnim);
            m_OpenSounded = true;
            play(black::FrontEnd::Sound::Expand);
        }
    }

    std::size_t MenuPageScene::focus() const noexcept
    {
        return m_Focus;
    }

    void MenuPageScene::update(const scene::FrameTime& time, scene::SceneInput&)
    {
        if (!m_HasFont)
        {
            setFont();
        }
        refreshLabels();
        // The clips play on the movie's clock; with animations off, they are where they stop.
        advance(interface::MenuTiming::animations() ? movieMilliseconds(time.Delta) / FrameMilliseconds : ClipFrames + ButtonSelector::ScanFrames);
        showRulers();
        showRows();
        showMarkers();
        showTitle();
        showSelector();
        const float played = interface::MenuTiming::animations() ? movieMilliseconds(time.Delta) : ClosedAt;
        if (m_Released)
        {
            m_Played += played;
            m_TextFrame = std::min(m_TextFrame + played / FrameMilliseconds, textFrames(m_TextAnim));
            return;
        }
        const FrontEnd* const frontEnd = FrontEnd::current();
        if (!frontEnd || frontEnd->PageState != FrontEnd::RunningPage)
        {
            return;
        }
        m_Played += movieMilliseconds(time.Delta);
        m_TextFrame = interface::MenuTiming::animations() ? std::min(m_TextFrame + movieMilliseconds(time.Delta) / FrameMilliseconds, textFrames(m_TextAnim)) : textFrames(m_TextAnim);
        if (!m_OpenSounded && m_Played >= OpenSoundAt)
        {
            m_OpenSounded = true;
            play(black::FrontEnd::Sound::Expand);
        }
    }

    void MenuPageScene::frontEndUpdate(FrontEnd& frontEnd)
    {
        // The movie's Update takes input from its first frame until it is let go; once a
        // page is asked for, the front end moves on.
        if (m_Released || !frontEnd.requested().empty())
        {
            return;
        }
        switch (frontEnd.Input)
        {
        case MenuInput::Up:
            move(-1);
            break;
        case MenuInput::Down:
            move(1);
            break;
        case MenuInput::Confirm:
            play(!m_Rows.empty() && confirm(frontEnd, m_Focus) ? black::FrontEnd::Sound::Proceed : black::FrontEnd::Sound::Cancel);
            break;
        case MenuInput::Back:
            play(goBack(frontEnd) ? black::FrontEnd::Sound::Back : black::FrontEnd::Sound::Cancel);
            break;
        default:
            break;
        }
    }

    bool MenuPageScene::release()
    {
        // Let go before it opened, it is gone at once, as the front end has it.
        if (!playsOut(std::min(m_Played, OpenedAt) / FrameMilliseconds, LastFrame + 1u))
        {
            return false;
        }
        m_Released = true;
        m_Played = interface::MenuTiming::animations() ? 0.f : ClosedAt;
        play(black::FrontEnd::Sound::Collapse);
        return true;
    }

    bool MenuPageScene::playedOut() const
    {
        return m_Released && m_Played >= ClosedAt;
    }

    void MenuPageScene::move(std::ptrdiff_t step)
    {
        // A button with no neighbour does nothing (ChangeFocusButton).
        if (m_Rows.size() < 2)
        {
            return;
        }
        const auto count = static_cast<std::ptrdiff_t>(m_Rows.size());
        // ChangeFocusButton: the old button let go, the selector's Scan played, the selector
        // gliding from where it stands, the new button highlighted.
        play(black::FrontEnd::Sound::Scroll);
        unhighlight(m_Rows[m_Focus]);
        m_Scanning = true;
        if (m_SelectorFrom)
        {
            m_SelectorFrom = m_SelectorTop;
        }
        if (m_ScrollFrom)
        {
            m_ScrollFrom = m_Scroll;
        }
        m_Focus = static_cast<std::size_t>((static_cast<std::ptrdiff_t>(m_Focus) + step + count) % count);
        highlight(m_Rows[m_Focus]);
    }

    void MenuPageScene::highlight(Row& row) noexcept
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

    void MenuPageScene::unhighlight(Row& row) noexcept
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
