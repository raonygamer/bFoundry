#include "LoadingScene.hpp"

#include <foundry/GPointer.hpp>
#include <foundry/Logger.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/fixes/ContainerLayout.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <cmath>
#include <cstring>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using namespace scene;

        // The movie's stage, in whose units its bullets fly, and its frame rate.
        constexpr Point Stage = { 640.f, 480.f };
        constexpr float FrameSeconds = 1.f / 30.f;
        // A bullet's flight, which loops.
        constexpr std::size_t FlightFrames = 35;

        // Apt draws the movies' colours at half intensity, which the game's gamma ramp brings
        // back up; the runtime draws through the same ramp.
        constexpr Colour Shaded = { 0.5f, 0.5f, 0.5f, 1.f };

        // The texture page: the glint above, the bullet below.
        constexpr Rect GlintUV = { 0.f, 0.f, 0.5f, 0.5f };
        constexpr Rect BulletUV = { 0.f, 0.5f, 1.f, 0.5f };
        constexpr Point GlintSize = { 64.f, 128.f };
        constexpr Point BulletSize = { 128.f, 128.f };
        // The glint over the bullet, in the bullet's units.
        constexpr Point GlintOffset = { -2.f, 8.f };
        constexpr float GlintScale = 2.1f;

        // A frame of a flight, as the movie keys it: a matrix that rotates and scales alike
        // on both axes (A and B of [A -B; B A]) and moves.
        struct ArcKey
        {
            float A, B, X, Y;
        };

        // The movie's sprite 8.
        constexpr std::array<ArcKey, FlightFrames> ArcA = { {
            ArcKey{ 0.492f, 0.34f, -435.8f, 298.6f },
            ArcKey{ 0.547f, 0.304f, -393.15f, 280.65f },
            ArcKey{ 0.599f, 0.261f, -350.7f, 262.55f },
            ArcKey{ 0.647f, 0.211f, -309.35f, 244.55f },
            ArcKey{ 0.69f, 0.157f, -268.95f, 226.85f },
            ArcKey{ 0.728f, 0.099f, -229.7f, 209.45f },
            ArcKey{ 0.759f, 0.037f, -191.25f, 192.2f },
            ArcKey{ 0.785f, -0.028f, -154.f, 175.4f },
            ArcKey{ 0.804f, -0.096f, -117.55f, 158.7f },
            ArcKey{ 0.817f, -0.167f, -82.1f, 142.4f },
            ArcKey{ 0.823f, -0.237f, -47.55f, 126.4f },
            ArcKey{ 0.823f, -0.309f, -13.9f, 110.8f },
            ArcKey{ 0.817f, -0.381f, 18.7f, 95.45f },
            ArcKey{ 0.805f, -0.452f, 50.45f, 80.45f },
            ArcKey{ 0.789f, -0.519f, 81.4f, 65.85f },
            ArcKey{ 0.767f, -0.585f, 111.45f, 51.55f },
            ArcKey{ 0.739f, -0.65f, 140.55f, 37.6f },
            ArcKey{ 0.708f, -0.711f, 168.85f, 24.f },
            ArcKey{ 0.673f, -0.77f, 196.25f, 10.75f },
            ArcKey{ 0.635f, -0.825f, 222.85f, -2.1f },
            ArcKey{ 0.593f, -0.877f, 248.55f, -14.5f },
            ArcKey{ 0.548f, -0.926f, 273.4f, -26.7f },
            ArcKey{ 0.502f, -0.971f, 297.45f, -38.45f },
            ArcKey{ 0.456f, -1.011f, 320.6f, -49.8f },
            ArcKey{ 0.408f, -1.048f, 342.95f, -60.7f },
            ArcKey{ 0.358f, -1.082f, 364.35f, -71.3f },
            ArcKey{ 0.309f, -1.112f, 385.1f, -81.5f },
            ArcKey{ 0.258f, -1.139f, 404.9f, -91.3f },
            ArcKey{ 0.207f, -1.163f, 423.95f, -100.8f },
            ArcKey{ 0.161f, -1.184f, 442.1f, -109.8f },
            ArcKey{ 0.111f, -1.202f, 459.5f, -118.4f },
            ArcKey{ 0.064f, -1.217f, 476.1f, -126.7f },
            ArcKey{ 0.017f, -1.23f, 491.7f, -134.5f },
            ArcKey{ -0.022f, -1.24f, 506.7f, -142.f },
            ArcKey{ -0.065f, -1.248f, 520.75f, -149.05f },
        } };
        // The movie's sprite 17.
        constexpr std::array<ArcKey, FlightFrames> ArcB = { {
            ArcKey{ 0.474f, 0.363f, -365.75f, 270.75f },
            ArcKey{ 0.491f, 0.338f, -325.3f, 257.25f },
            ArcKey{ 0.508f, 0.313f, -285.7f, 244.05f },
            ArcKey{ 0.521f, 0.29f, -246.75f, 231.15f },
            ArcKey{ 0.535f, 0.264f, -208.7f, 218.5f },
            ArcKey{ 0.547f, 0.239f, -171.5f, 206.15f },
            ArcKey{ 0.557f, 0.214f, -135.f, 194.05f },
            ArcKey{ 0.566f, 0.19f, -99.35f, 182.2f },
            ArcKey{ 0.573f, 0.165f, -64.55f, 170.55f },
            ArcKey{ 0.58f, 0.142f, -30.45f, 159.3f },
            ArcKey{ 0.585f, 0.117f, 2.8f, 148.2f },
            ArcKey{ 0.59f, 0.094f, 35.2f, 137.45f },
            ArcKey{ 0.593f, 0.071f, 66.85f, 126.95f },
            ArcKey{ 0.595f, 0.047f, 97.65f, 116.75f },
            ArcKey{ 0.597f, 0.026f, 127.75f, 106.75f },
            ArcKey{ 0.597f, 0.005f, 157.05f, 97.1f },
            ArcKey{ 0.597f, -0.014f, 185.45f, 87.65f },
            ArcKey{ 0.596f, -0.034f, 213.1f, 78.35f },
            ArcKey{ 0.595f, -0.055f, 240.05f, 69.55f },
            ArcKey{ 0.593f, -0.073f, 266.1f, 60.8f },
            ArcKey{ 0.59f, -0.091f, 291.3f, 52.45f },
            ArcKey{ 0.587f, -0.109f, 315.7f, 44.4f },
            ArcKey{ 0.583f, -0.127f, 339.4f, 36.5f },
            ArcKey{ 0.58f, -0.142f, 362.15f, 28.9f },
            ArcKey{ 0.576f, -0.158f, 384.15f, 21.65f },
            ArcKey{ 0.571f, -0.173f, 405.45f, 14.55f },
            ArcKey{ 0.567f, -0.187f, 425.85f, 7.8f },
            ArcKey{ 0.562f, -0.202f, 445.55f, 1.2f },
            ArcKey{ 0.557f, -0.214f, 464.3f, -5.05f },
            ArcKey{ 0.552f, -0.226f, 482.3f, -11.f },
            ArcKey{ 0.547f, -0.238f, 499.55f, -16.75f },
            ArcKey{ 0.543f, -0.248f, 515.95f, -22.2f },
            ArcKey{ 0.537f, -0.26f, 531.65f, -27.45f },
            ArcKey{ 0.533f, -0.269f, 546.4f, -32.35f },
            ArcKey{ 0.528f, -0.279f, 560.5f, -36.9f },
        } };
        // The movie's sprite 18.
        constexpr std::array<ArcKey, FlightFrames> ArcC = { {
            ArcKey{ 0.519f, 0.297f, -402.85f, 286.2f },
            ArcKey{ 0.544f, 0.266f, -361.75f, 270.15f },
            ArcKey{ 0.567f, 0.236f, -321.5f, 254.45f },
            ArcKey{ 0.589f, 0.203f, -281.9f, 239.f },
            ArcKey{ 0.607f, 0.172f, -243.25f, 224.f },
            ArcKey{ 0.625f, 0.136f, -205.45f, 209.25f },
            ArcKey{ 0.639f, 0.102f, -168.45f, 194.8f },
            ArcKey{ 0.652f, 0.069f, -132.25f, 180.65f },
            ArcKey{ 0.662f, 0.032f, -96.85f, 166.85f },
            ArcKey{ 0.67f, -0.f, -62.25f, 153.4f },
            ArcKey{ 0.676f, -0.036f, -28.45f, 140.25f },
            ArcKey{ 0.681f, -0.069f, 4.5f, 127.4f },
            ArcKey{ 0.683f, -0.105f, 36.65f, 114.85f },
            ArcKey{ 0.683f, -0.139f, 67.95f, 102.65f },
            ArcKey{ 0.683f, -0.171f, 98.5f, 90.8f },
            ArcKey{ 0.68f, -0.205f, 128.25f, 79.2f },
            ArcKey{ 0.676f, -0.237f, 157.15f, 67.85f },
            ArcKey{ 0.67f, -0.268f, 185.15f, 57.f },
            ArcKey{ 0.664f, -0.297f, 212.45f, 46.3f },
            ArcKey{ 0.656f, -0.328f, 238.9f, 36.f },
            ArcKey{ 0.647f, -0.356f, 264.5f, 26.f },
            ArcKey{ 0.639f, -0.382f, 289.35f, 16.3f },
            ArcKey{ 0.628f, -0.409f, 313.35f, 7.f },
            ArcKey{ 0.617f, -0.433f, 336.5f, -2.1f },
            ArcKey{ 0.605f, -0.458f, 358.95f, -10.8f },
            ArcKey{ 0.594f, -0.479f, 380.45f, -19.2f },
            ArcKey{ 0.581f, -0.502f, 401.25f, -27.35f },
            ArcKey{ 0.568f, -0.522f, 421.2f, -35.05f },
            ArcKey{ 0.557f, -0.54f, 440.4f, -42.6f },
            ArcKey{ 0.543f, -0.56f, 458.65f, -49.65f },
            ArcKey{ 0.531f, -0.577f, 476.15f, -56.5f },
            ArcKey{ 0.518f, -0.593f, 492.85f, -63.f },
            ArcKey{ 0.506f, -0.607f, 508.65f, -69.3f },
            ArcKey{ 0.493f, -0.622f, 523.8f, -75.f },
            ArcKey{ 0.483f, -0.636f, 538.f, -80.6f },
        } };
        // The movie's sprite 19.
        constexpr std::array<ArcKey, FlightFrames> ArcD = { {
            ArcKey{ 0.348f, 0.486f, -372.3f, 287.45f },
            ArcKey{ 0.386f, 0.479f, -331.1f, 269.7f },
            ArcKey{ 0.424f, 0.469f, -290.9f, 252.4f },
            ArcKey{ 0.461f, 0.456f, -251.35f, 235.3f },
            ArcKey{ 0.497f, 0.442f, -212.65f, 218.7f },
            ArcKey{ 0.532f, 0.425f, -174.65f, 202.4f },
            ArcKey{ 0.567f, 0.406f, -137.65f, 186.45f },
            ArcKey{ 0.6f, 0.384f, -101.4f, 170.85f },
            ArcKey{ 0.631f, 0.362f, -66.f, 155.65f },
            ArcKey{ 0.661f, 0.338f, -31.3f, 140.7f },
            ArcKey{ 0.69f, 0.312f, 2.5f, 126.2f },
            ArcKey{ 0.717f, 0.284f, 35.45f, 112.f },
            ArcKey{ 0.742f, 0.256f, 67.7f, 98.2f },
            ArcKey{ 0.765f, 0.227f, 99.f, 84.75f },
            ArcKey{ 0.787f, 0.197f, 129.55f, 71.5f },
            ArcKey{ 0.806f, 0.168f, 159.3f, 58.75f },
            ArcKey{ 0.825f, 0.138f, 188.2f, 46.3f },
            ArcKey{ 0.842f, 0.104f, 216.35f, 34.2f },
            ArcKey{ 0.857f, 0.075f, 243.7f, 22.5f },
            ArcKey{ 0.87f, 0.043f, 270.1f, 11.05f },
            ArcKey{ 0.882f, 0.012f, 295.8f, 0.f },
            ArcKey{ 0.893f, -0.016f, 320.6f, -10.65f },
            ArcKey{ 0.902f, -0.047f, 344.7f, -21.f },
            ArcKey{ 0.91f, -0.076f, 367.95f, -30.95f },
            ArcKey{ 0.916f, -0.105f, 390.35f, -40.65f },
            ArcKey{ 0.922f, -0.134f, 411.9f, -49.95f },
            ArcKey{ 0.926f, -0.164f, 432.8f, -58.8f },
            ArcKey{ 0.929f, -0.19f, 452.6f, -67.45f },
            ArcKey{ 0.932f, -0.216f, 471.85f, -75.7f },
            ArcKey{ 0.933f, -0.242f, 490.1f, -83.6f },
            ArcKey{ 0.934f, -0.268f, 507.65f, -91.15f },
            ArcKey{ 0.934f, -0.291f, 524.4f, -98.35f },
            ArcKey{ 0.934f, -0.314f, 540.3f, -105.2f },
            ArcKey{ 0.933f, -0.336f, 555.35f, -111.65f },
            ArcKey{ 0.932f, -0.359f, 569.6f, -117.8f },
        } };

        constexpr std::array<const std::array<ArcKey, FlightFrames>*, 4> Arcs = { &ArcA, &ArcB, &ArcC, &ArcD };

        // The glint's opacity over a flight, by frame: in from frame 7, out by 24.
        constexpr std::array<std::pair<int, float>, 16> GlintKeys = { {
            { 0, 0.f },
            { 7, 0.f },
            { 8, 77.f / 255.f },
            { 9, 141.f / 255.f },
            { 10, 191.f / 255.f },
            { 11, 227.f / 255.f },
            { 12, 248.f / 255.f },
            { 13, 1.f },
            { 17, 251.f / 255.f },
            { 18, 239.f / 255.f },
            { 19, 219.f / 255.f },
            { 20, 191.f / 255.f },
            { 21, 155.f / 255.f },
            { 22, 111.f / 255.f },
            { 23, 59.f / 255.f },
            { 24, 0.f },
        } };

        // A bullet as the movie's main timeline places it: its flight, where on the stage,
        // and the frame it starts on; each loops from then on.
        struct Launch
        {
            // In Arcs.
            std::size_t Arc;
            Point Origin;
            int Start;
        };

        constexpr std::array<Launch, 8> Launches = { {
            { 0, { 308.05f, 81.95f }, 0 },
            { 1, { 242.75f, 80.85f }, 4 },
            { 2, { 273.05f, 82.95f }, 9 },
            { 3, { 253.55f, 71.7f }, 14 },
            { 2, { 273.85f, 63.05f }, 19 },
            { 0, { 315.05f, 65.1f }, 24 },
            { 1, { 238.75f, 77.75f }, 29 },
            { 1, { 238.75f, 59.8f }, 34 },
        } };

        // LOADING, the line under it and the squares along the line's end, as the movie
        // places them on its stage: one group, which UI SCALE sizes, its own size and place
        // the movie's.
        constexpr Rect Bar = { 53.95f, 340.5f, 532.1f, 34.6f };
        // The movie's text field, at the group's top left: the string named, in the game's
        // first font.
        constexpr std::string_view LabelName = "FE_LOADING";
        constexpr float LabelSize = 30.f;
        // Where Apt sets a field's text: its bounds' top left, which the movie's field has 2
        // above and left of its origin, plus 2 across and 6 down (0x118764).
        constexpr Point LabelBounds = { -2.f, -2.f };
        constexpr Point LabelInset = { 2.f, 6.f };
        constexpr Point LabelOffset = { LabelBounds.X + LabelInset.X, LabelBounds.Y + LabelInset.Y };
        // LOADING's opacity, by frame: down to half and back, over 40.
        constexpr std::size_t PulseFrames = 40;
        // The line: its square stretched, centred under the text at the group's bottom.
        constexpr Point LineSize = { 530.2f, 2.f };
        // The squares, the movie's 8 at 0.571 times 1.75, 20 of its units apart at 0.571,
        // centred on (545.23, 365.05) the first.
        constexpr std::size_t SquareCount = 4;
        constexpr float SquareSize = 8.f;
        constexpr float SquareSpacing = 0.571f * 20.f - SquareSize;
        constexpr Point FirstSquare = { 545.23f, 365.05f };
        // A run of the squares, which loops.
        constexpr std::size_t RunFrames = 25;
        // The opacities a square goes through after it lights, two frames each.
        constexpr std::array<float, 4> Trail = { 1.f, 178.f / 255.f, 127.f / 255.f, 76.f / 255.f };
        // The first's, which skips the third.
        constexpr std::array<float, 4> FirstTrail = { 1.f, 178.f / 255.f, 76.f / 255.f, 76.f / 255.f };

        // Where a box of size sits in parent at its top left corner, as a layout aligns it.
        Point alignment(Point corner, Point size, Point parent) noexcept
        {
            return { corner.X / (parent.X - size.X), corner.Y / (parent.Y - size.Y) };
        }

        std::shared_ptr<const AnimationClip> flight(const std::array<ArcKey, FlightFrames>& arc)
        {
            auto clip = std::make_shared<AnimationClip>();
            clip->Length = static_cast<float>(FlightFrames) * FrameSeconds;
            AnimationTrack x{ .Property = AnimatedProperty::TranslationX };
            AnimationTrack y{ .Property = AnimatedProperty::TranslationY };
            AnimationTrack rotation{ .Property = AnimatedProperty::Rotation };
            AnimationTrack scale{ .Property = AnimatedProperty::Scale };
            float previous = 0.f;
            for (std::size_t frame = 0; frame < arc.size(); frame++)
            {
                const ArcKey& key = arc[frame];
                const float time = static_cast<float>(frame) * FrameSeconds;
                // Kept within half a turn of the key before, so that it turns the short way.
                float angle = std::atan2(key.B, key.A);
                if (frame != 0)
                {
                    angle = previous + std::remainder(angle - previous, 2.f * std::numbers::pi_v<float>);
                }
                previous = angle;
                x.Keys.push_back({ time, key.X });
                y.Keys.push_back({ time, key.Y });
                rotation.Keys.push_back({ time, angle });
                scale.Keys.push_back({ time, std::hypot(key.A, key.B) });
            }
            AnimationTrack glint{ .Target = "glint", .Property = AnimatedProperty::Opacity };
            for (const auto& [frame, opacity] : GlintKeys)
            {
                glint.Keys.push_back({ static_cast<float>(frame) * FrameSeconds, opacity });
            }
            // Hidden until it starts.
            AnimationTrack shown{ .Property = AnimatedProperty::Visible, .Keys = { { 0.f, 1.f } } };
            clip->Tracks = { std::move(x), std::move(y), std::move(rotation), std::move(scale), std::move(glint), std::move(shown) };
            return clip;
        }

        std::shared_ptr<const AnimationClip> pulse()
        {
            auto clip = std::make_shared<AnimationClip>();
            clip->Length = static_cast<float>(PulseFrames) * FrameSeconds;
            clip->Tracks = { AnimationTrack{ .Property = AnimatedProperty::Opacity,
                                             .Keys = { { 0.f, 1.f }, { 19.f * FrameSeconds, 127.f / 255.f }, { 39.f * FrameSeconds, 1.f } } } };
            return clip;
        }

        // Each square lights two frames after the one before, and dims through its trail.
        std::shared_ptr<const AnimationClip> run()
        {
            auto clip = std::make_shared<AnimationClip>();
            clip->Length = static_cast<float>(RunFrames) * FrameSeconds;
            for (std::size_t square = 0; square < SquareCount; square++)
            {
                const std::array<float, 4>& trail = square == 0 ? FirstTrail : Trail;
                AnimationTrack track{ .Target = std::to_string(square), .Property = AnimatedProperty::Opacity };
                track.Keys.push_back({ 0.f, 0.f });
                const std::size_t lit = 2 * square;
                for (std::size_t step = 0; step <= trail.size(); step++)
                {
                    const float opacity = step < trail.size() ? trail[step] : 0.f;
                    track.Keys.push_back({ static_cast<float>(lit + 2 * step) * FrameSeconds, opacity, Curve::Step });
                }
                clip->Tracks.push_back(std::move(track));
            }
            return clip;
        }

        // The string named in the language shown, as the movie's "$" asks for it: none where
        // the game has none.
        std::string gameString(std::string_view name)
        {
            if (!black::StringTable::lookup || !black::StringTable::current)
            {
                return {};
            }
            const bjit::Address table = *black::StringTable::current;
            if (table == 0)
            {
                return {};
            }
            const GPointer<const char> text = black::StringTable::lookup.withRegisters({ { bjit::Register::ECX, table } }, game::nameHash(name));
            return text ? std::string(text.get(), strnlen(text.get(), 256)) : std::string();
        }

        NodeID box(NodeTree& tree, NodeID parent, std::string_view name, Point size)
        {
            const NodeID made = tree.create(parent, name);
            Layout& layout = tree.editLayout(made);
            layout.Width = Length::fixed(size.X);
            layout.Height = Length::fixed(size.Y);
            return made;
        }

        NodeID image(NodeTree& tree, NodeID parent, const char* name, bjit::Address texture, const Rect& uv, Point size)
        {
            const NodeID made = tree.create(parent, name);
            Layout& layout = tree.editLayout(made);
            layout.Width = Length::fixed(size.X);
            layout.Height = Length::fixed(size.Y);
            // Centred on its parent's point.
            layout.Align = { 0.5f, 0.5f };
            tree.add<Image>(made, Image{ .ID = texture, .UV = uv, .Tint = Shaded });
            return made;
        }
    }

    std::unique_ptr<PageScene> LoadingScene::make()
    {
        // The game's own lookup, by its own name for the movie, in the containers it loaded.
        fixes::layout::FrontEnd* const frontEnd = fixes::layout::FrontEnd::current();
        if (!frontEnd || !black::FrontEnd::findMovie || !black::FrontEnd::loadingScreenMovie)
        {
            return nullptr;
        }
        const GPointer<const fixes::layout::ContainerEntry> entry = black::FrontEnd::findMovie.withRegisters({ { bjit::Register::EAX, black::FrontEnd::loadingScreenMovie.address() } }, GPointer<fixes::layout::FrontEnd>::of(frontEnd));
        const bjit::Address texture = entry && entry->Movie && entry->Movie->PageCount > 0 ? entry->Movie->Pages[0] : 0;
        if (texture == 0)
        {
            Logger::warn("ui: loading screen: texture not loaded");
            return nullptr;
        }
        return std::make_unique<LoadingScene>(texture);
    }

    LoadingScene::LoadingScene(bjit::Address texture)
    {
        NodeTree& tree = nodes();
        const NodeID background = tree.create(tree.root(), "background");
        tree.add<Fill>(background, Fill{ .Tint = rgba(0, 0, 0) });

        // The movie's units, 480 lines high whatever UI SCALE, and its 4:3 stage centred in
        // them. The flights run past the stage's sides, as the movie's do, so on a wider
        // display they cross it from edge to edge as the movie's did there.
        const NodeID bullets = tree.create(tree.root(), "bullets");
        tree.add<CanvasScaler>(bullets, CanvasScaler{ .Reference = Stage, .FollowsUIScale = false });
        const NodeID field = tree.create(bullets, "stage");
        Layout& stage = tree.editLayout(field);
        stage.Width = Length::fixed(Stage.X);
        stage.Height = Length::fixed(Stage.Y);
        stage.Align = { 0.5f, 0.5f };

        std::array<std::shared_ptr<const AnimationClip>, Arcs.size()> flights;
        for (std::size_t arc = 0; arc < Arcs.size(); arc++)
        {
            flights[arc] = flight(*Arcs[arc]);
        }
        for (std::size_t index = 0; index < Launches.size(); index++)
        {
            const Launch& launch = Launches[index];
            // A point where the movie places it on the stage.
            const NodeID bullet = tree.create(field, "bullet");
            Layout& layout = tree.editLayout(bullet);
            layout.Width = Length::fixed(0.f);
            layout.Height = Length::fixed(0.f);
            layout.Align = { launch.Origin.X / Stage.X, launch.Origin.Y / Stage.Y };
            tree.editTransform(bullet).Visible = false;
            image(tree, bullet, "body", texture, BulletUV, BulletSize);
            const NodeID glint = image(tree, bullet, "glint", texture, GlintUV, GlintSize);
            Transform& shine = tree.editTransform(glint);
            shine.Translation = GlintOffset;
            shine.Scale = { GlintScale, GlintScale };
            shine.Opacity = 0.f;
            tree.add<Animation>(bullet, Animation{ .Clip = flights[launch.Arc], .Time = -static_cast<float>(launch.Start) * FrameSeconds, .AtEnd = Animation::Ending::Loop });
        }

        // The movie's units again, which UI SCALE sizes, and the group placed in them as on
        // the stage: centred across, as far down.
        const NodeID interface = tree.create(tree.root(), "interface");
        tree.add<CanvasScaler>(interface, CanvasScaler{ .Reference = Stage });
        const Point barSize = { Bar.Width, Bar.Height };
        const NodeID bar = box(tree, interface, "bar", barSize);
        tree.editLayout(bar).Align = alignment({ Bar.X, Bar.Y }, barSize, Stage);

        m_Label = tree.create(bar, "label");
        Layout& label = tree.editLayout(m_Label);
        label.Width = Length::fit();
        label.Height = Length::fit();
        label.Margin.Left = LabelOffset.X;
        label.Margin.Top = LabelOffset.Y;
        tree.add<Text>(m_Label, Text{ .Value = gameString(LabelName), .Size = LabelSize, .Tint = Shaded });
        tree.add<Animation>(m_Label, Animation{ .Clip = pulse(), .AtEnd = Animation::Ending::Loop });
        setFont();

        const NodeID line = box(tree, bar, "line", LineSize);
        tree.editLayout(line).Align = { 0.5f, 1.f };
        tree.add<Fill>(line, Fill{ .Tint = Shaded });

        const float squaresWidth = SquareCount * SquareSize + (SquareCount - 1) * SquareSpacing;
        const Point squaresSize = { squaresWidth, SquareSize };
        const NodeID squares = box(tree, bar, "squares", squaresSize);
        const Point squaresCorner = { FirstSquare.X - SquareSize / 2.f - Bar.X, FirstSquare.Y - SquareSize / 2.f - Bar.Y };
        tree.editLayout(squares).Align = alignment(squaresCorner, squaresSize, barSize);
        tree.add<Stack>(squares, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = SquareSpacing });
        for (std::size_t index = 0; index < SquareCount; index++)
        {
            const NodeID square = box(tree, squares, std::to_string(index), { SquareSize, SquareSize });
            tree.add<Fill>(square, Fill{ .Tint = Shaded });
            tree.editTransform(square).Opacity = 0.f;
        }
        tree.add<Animation>(squares, Animation{ .Clip = run(), .AtEnd = Animation::Ending::Loop });
    }

    void LoadingScene::update(const scene::FrameTime&, scene::SceneInput&)
    {
        if (!m_HasFont)
        {
            setFont();
        }
    }

    bool LoadingScene::setFont()
    {
        const GPointer<const Font> font = bigFont();
        Text* const text = font ? nodes().edit<Text>(m_Label) : nullptr;
        if (!text)
        {
            return false;
        }
        text->Font = font.address();
        m_HasFont = true;
        return true;
    }
}
