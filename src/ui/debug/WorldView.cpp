#include <foundry/debug/FlatUnit.hpp>
#include <foundry/ui/debug/WorldView.hpp>

#include <foundry/black/Camera.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/debug/GuideLayer.hpp>
#include <foundry/debug/MissionTools.hpp>

#include <algorithm>
#include <cmath>
#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/display/DisplaySettings.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/host/Presentation.hpp>
#include <numeric>

namespace foundry::ui::debug
{
    namespace
    {
        using namespace scene;
        using black::Vector3;

        /// @param a Origin.
        /// @param b Displacement.
        /// @param scale Multiplier for the displacement.
        /// @return Offset point.
        Vector3 Offset(Vector3 a, Vector3 b, float scale)
        {
            for (std::size_t i = 0; i < 3; ++i)
            {
                a[i] += b[i] * scale;
            }
            return a;
        }

        /// @param a First direction.
        /// @param b Second direction.
        /// @return Oriented cross product.
        Vector3 Cross(Vector3 a, Vector3 b)
        {
            return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
        }

        /// @note USA 0x1EE94B finishes the first world list. Both viewmodel paths
        /// (0x1EE97C and 0x1EEB2B) and the interface follow this point.
        constexpr game::CodeSite AfterWorld = { { 0x001EE950 }, "A1 ? ? ? ? 83 B8 D4 30 08 00 01 74 2A 8A 88" };

        /// Wireframe batch using the game's view transform and clip planes.
        struct Projection
        {
            std::vector<foundry::host::render::NativeVertex>& Vertices; ///< Reused output buffer.
            const black::RenderCamera& Camera;                          ///< RenderWare projection used for this pass.
            Point Size;                                                 ///< Target dimensions in title pixels.
            Point Scale;                                                ///< Logical to title pixel scale.

            /// @param world World position.
            /// @return Homogeneous coordinates with the origin at the top left.
            Vector3 View(Vector3 world) const
            {
                const auto& matrix = Camera.Projection;
                auto result = matrix[3].Direction;
                for (std::size_t i = 0; i < 3; ++i)
                {
                    result = Offset(result, matrix[i].Direction, world[i]);
                }
                return result;
            }

            /// @param view Clipped position.
            /// @return Position on a square-pixel canvas with the game's aspect ratio.
            Point Screen(Vector3 view) const
            {
                return { Size.X * view[0] / view[2], Size.Y * view[1] / view[2] };
            }

            /// @param z Distance along the camera axis.
            /// @return Perspective depth in the scene's zero-to-one range.
            float Depth(float z) const
            {
                return std::clamp((1.f - Camera.NearPlane / z) / (1.f - Camera.NearPlane / Camera.FarPlane), 0.f, 1.f);
            }

            /// Clips the segment in camera space before perspective division.
            /// @param from First world point.
            /// @param to Last world point.
            /// @param tint Line colour.
            /// @param arrow Draw a direction marker at the endpoint.
            void Segment(Vector3 from, Vector3 to, Colour tint, bool arrow = false) const
            {
                auto a = View(from);
                auto b = View(to);
                const auto clip = [&](float start, float end)
                {
                    if (!std::isfinite(start) || !std::isfinite(end) || (start < 0 && end < 0))
                    {
                        return false;
                    }
                    if ((start < 0) != (end < 0))
                    {
                        const auto t = start / (start - end);
                        const auto intersection = Offset(a, Offset(b, a, -1.f), t);
                        if (start < 0)
                            a = intersection;
                        else
                            b = intersection;
                    }
                    return true;
                };
                if (!clip(a[2] - Camera.NearPlane, b[2] - Camera.NearPlane) ||
                    !clip(Camera.FarPlane - a[2], Camera.FarPlane - b[2]) ||
                    !clip(a[0], b[0]) || !clip(a[2] - a[0], b[2] - b[0]) ||
                    !clip(a[1], b[1]) || !clip(a[2] - a[1], b[2] - b[1]))
                {
                    return;
                }
                const Point first = Screen(a);
                const Point last = Screen(b);
                const Point gap = last - first;
                const float length = std::hypot(gap.X, gap.Y);
                if (!(length > .001f))
                {
                    return;
                }
                const Point side = Point{ -gap.Y, gap.X } * ((arrow ? 1.1f : .8f) / length);
                std::uint32_t colour = 0;
                for (unsigned i = 0; i < 4; ++i)
                {
                    colour |= static_cast<std::uint32_t>(tint[i] * 255.f + .5f) << (i * 8);
                }
                const auto emit = [&](Point point, float z)
                {
                    const Point pixel = point.Scaled(Scale);
                    Vertices.push_back({ pixel.X, pixel.Y, .5f, .5f, colour, z });
                };
                const float nearDepth = Depth(a[2]);
                const float farDepth = Depth(b[2]);
                emit(first - side, nearDepth);
                emit(first + side, nearDepth);
                emit(last - side, farDepth);
                emit(last - side, farDepth);
                emit(first + side, nearDepth);
                emit(last + side, farDepth);
                if (arrow && length > 4.f)
                {
                    const Point along = gap * (std::min(8.f, length * .45f) / length);
                    const Point wing = Point{ -along.Y, along.X } * .5f;
                    emit(last, farDepth);
                    emit(last - along + wing, farDepth);
                    emit(last - along - wing, farDepth);
                }
            }

            /// Clips a solid tile against the camera planes before hardware viewport clipping.
            /// @param points Corners in homogeneous view space.
            /// @param colour Packed RGBA.
            void Tile(const std::array<Vector3, 4>& points, std::uint32_t colour) const
            {
                std::array<Vector3, 6> polygon = {};
                std::ranges::copy(points, polygon.begin());
                std::size_t count = 4;
                for (const float plane : { Camera.NearPlane, Camera.FarPlane })
                {
                    const bool nearClip = plane == Camera.NearPlane;
                    const auto inside = [&](Vector3 v)
                    {
                        return nearClip ? v[2] >= plane : v[2] <= plane;
                    };
                    std::array<Vector3, 6> output = {};
                    std::size_t n = 0;
                    Vector3 last = polygon[count - 1];
                    for (std::size_t i = 0; i < count; ++i)
                    {
                        const auto current = polygon[i];
                        if (inside(last) != inside(current))
                        {
                            const float t = (plane - last[2]) / (current[2] - last[2]);
                            output[n++] = { std::lerp(last[0], current[0], t), std::lerp(last[1], current[1], t), plane };
                        }
                        if (inside(current))
                            output[n++] = current;
                        last = current;
                    }
                    if (n < 3)
                        return;
                    count = n;
                    polygon = output;
                }
                const auto emit = [&](Vector3 point)
                {
                    const auto pixel = Screen(point).Scaled(Scale);
                    Vertices.push_back({ pixel.X, pixel.Y, .5f, .5f, colour, Depth(point[2]) });
                };
                for (std::size_t i = 2; i < count; ++i)
                {
                    emit(polygon[0]);
                    emit(polygon[i - 1]);
                    emit(polygon[i]);
                }
            }

            /// Emits alternating one-metre squares in two rows of shared projected corners.
            /// @param centre Top centre of the stationary floor.
            void Deck(Vector3 centre) const
            {
                constexpr int Radius = foundry::debug::FlatUnit::Radius;
                std::array<Vector3, Radius * 2 + 1> row = {};
                for (int z = -Radius; z <= Radius; ++z)
                {
                    Vector3 left = {};
                    Vector3 aboveLeft = {};
                    for (int x = -Radius; x <= Radius; ++x)
                    {
                        auto& above = row[static_cast<std::size_t>(x + Radius)];
                        const auto next = View({ centre[0] + static_cast<float>(x), centre[1], centre[2] + static_cast<float>(z) });
                        if (z > -Radius && x > -Radius)
                            Tile({ aboveLeft, above, next, left }, (x + z) % 2 ? 0xFF212826u : 0xFF535F5Cu);
                        aboveLeft = above;
                        above = next;
                        left = next;
                    }
                }
            }

            /// @param box An editor's outline.
            void Outline(const foundry::debug::GuideBox& box) const
            {
                const float sine = std::sin(box.Heading);
                const float cosine = std::cos(box.Heading);
                const auto world = [&](Vector3 v)
                {
                    return Vector3{ box.Centre[0] + v[0] * cosine + v[2] * sine, box.Centre[1] + v[1], box.Centre[2] - v[0] * sine + v[2] * cosine };
                };
                const Colour tint = { box.Tint[0], box.Tint[1], box.Tint[2], box.Tint[3] };
                const auto& half = box.Half;
                std::array<Vector3, 8> corners;
                for (unsigned i = 0; i < 8; ++i)
                {
                    corners[i] = world({ i & 1 ? half[0] : -half[0], i & 2 ? half[1] : -half[1], i & 4 ? half[2] : -half[2] });
                    for (unsigned bit : { 1u, 2u, 4u })
                    {
                        if (i & bit)
                            Segment(corners[i ^ bit], corners[i], tint);
                    }
                }
                if (box.Facing)
                {
                    Segment(box.Centre, world({ 0.f, 0.f, half[2] + .75f }), tint, true);
                }
            }

            /// @param box Live pose and dimensions.
            /// @param selected Emphasise the active fixture.
            /// @param solid Emit shaded faces instead of guides.
            void Box(const foundry::debug::BoxState& box, bool selected, bool solid) const
            {
                const auto& q = box.Orientation;
                const Vector3 axis = { q[0], q[1], q[2] };
                const auto world = [&](Vector3 v)
                {
                    const auto turn = Cross(axis, v);
                    const auto rotated = Offset(Offset(v, turn, 2.f * q[3]), Cross(axis, turn), 2.f);
                    return Offset(box.Position, rotated, 1.f);
                };
                const auto& half = box.Half;
                if (box.Floor)
                {
                    if (solid)
                        Deck(world({ 0.f, half[1], 0.f }));
                    return;
                }
                const auto tint = box.Fixed ? RGBA(127, 210, 230) : RGBA(246, 198, 122);
                std::array<Vector3, 8> corners;
                for (unsigned i = 0; i < 8; ++i)
                {
                    corners[i] = world({ i & 1 ? half[0] : -half[0], i & 2 ? half[1] : -half[1], i & 4 ? half[2] : -half[2] });
                    if (solid)
                    {
                        corners[i] = View(corners[i]);
                        continue;
                    }
                    for (unsigned bit : { 1u, 2u, 4u })
                    {
                        if (i & bit)
                            Segment(corners[i ^ bit], corners[i], selected ? RGBA(255, 143, 207) : tint);
                    }
                }
                if (!solid)
                    return;
                constexpr std::array<std::uint32_t, 3> Steel = { 0xFF473832u, 0xFF62493Du, 0xFF2C2523u };
                constexpr std::array<std::uint32_t, 3> Ochre = { 0xFF193D64u, 0xFF2F6391u, 0xFF152644u };
                const auto& colours = box.Fixed ? Steel : Ochre;
                for (unsigned i = 0; i < 3; ++i)
                {
                    const unsigned a = 1u << ((i + 1) % 3);
                    const unsigned b = 1u << ((i + 2) % 3);
                    for (const unsigned side : { 0u, 1u << i })
                    {
                        Tile({ corners[side], corners[side | a], corners[side | a | b], corners[side | b] }, colours[i]);
                    }
                }
            }
        };
    }

    namespace
    {
        /// @return Whether an editor outlines anything.
        bool HasOutlines()
        {
            return std::ranges::any_of(foundry::debug::GuideLayer::Registered(), [](const foundry::debug::GuideLayer* layer)
            {
                return layer && !layer->Get().empty();
            });
        }
    }

    WorldView::WorldView(foundry::debug::MissionTools& mission, const WorldLayers& options) :
        tools(mission),
        layers(options)
    {
    }

    WorldView::~WorldView()
    {
        observer.reset();
        if (white)
        {
            GetHost().Presentation->DestroyNativeImage(white);
        }
    }

    void WorldView::Update()
    {
        if (tools.GetScene().IsEmpty() && !layers.Contacts && !layers.Joints && !layers.Velocity && !HasOutlines())
        {
            observer.reset();
            return;
        }
        auto& runner = GetRunner();
        if (!observer && GetHost().Presentation)
        {
            auto& group = observer.emplace(*runner.Machine);
            if (game::Present(game::CodeSearch(*runner.Machine), "world guides", std::array{ AfterWorld }))
            {
                group.HookInstruction(AfterWorld.Address, [this](bjit::hook::InstructionContext&)
                {
                    Draw();
                });
            }
        }
    }

    void WorldView::Draw()
    {
        const auto* camera = black::Camera::Current ? black::Camera::Get() : nullptr;
        const auto* display = black::Display::Current ? black::Display::Get() : nullptr;
        if (!camera || !camera->Active || !display || display->Camera.Target.Get() != &camera->View || !foundry::debug::PlayerDirector::GetPlayer())
        {
            return;
        }
        const auto* render = display->Camera.Render.Get();
        if (!render || !(render->NearPlane > 0.f && render->FarPlane > render->NearPlane && display->Aspect > 0.f) || display->Width <= 0 || display->Height <= 0)
        {
            return;
        }
        vertices.clear();
        auto* settings = GetRuntime().GetFeatures().GetDisplay();
        const auto percent = settings ? settings->Render().GetPercent() : 100;
        const float lines = std::clamp(static_cast<float>(GetHost().Presentation->GetOutputSize()[1]) * static_cast<float>(percent) * .01f, 120.f, 720.f);
        const Point size = { lines * display->Aspect, lines };
        const float width = static_cast<float>(display->Width);
        const float height = static_cast<float>(display->Height);
        const Projection projection = { vertices, *render, size, { width / size.X, height / size.Y } };
        tools.GetScene().ReadBoxes(boxes);
        const bool solid = tools.GetLevels().Current() >= 9;
        for (const auto& box : boxes)
        {
            if (box.Floor || solid)
                projection.Box(box, false, true);
        }
        const auto geometry = vertices.size();
        for (const auto& box : boxes)
        {
            if (!box.Floor && (!solid || box.ID == layers.Selected))
                projection.Box(box, box.ID == layers.Selected, false);
        }
        for (const auto* const layer : foundry::debug::GuideLayer::Registered())
        {
            if (layer)
            {
                for (const auto& box : layer->Get())
                {
                    projection.Outline(box);
                }
            }
        }
        const auto step = layers.Velocity || layers.Contacts || layers.Joints ? tools.GetPhysics().GetStep(layers.Ago) : nullptr;
        const auto* system = black::PhysicsSystem::Current ? black::PhysicsSystem::Get() : nullptr;
        if (step && system && system->Active && step->World == system->Active->World.GetAddress())
        {
            if (layers.Velocity && step->Seconds > 0)
            {
                for (const auto& body : step->Bodies)
                {
                    projection.Segment(body.Position, Offset(body.Position, body.Linear, .25f / step->Seconds), RGBA(90, 238, 179), true);
                }
            }
            if (layers.Joints)
            {
                for (const auto& joint : step->Joints)
                {
                    if (joint.A != step->Fixed && joint.B != step->Fixed)
                    {
                        projection.Segment(joint.PositionA, joint.PositionB, RGBA(218, 137, 255));
                    }
                }
            }
            if (layers.Contacts)
            {
                for (const auto& contact : step->Contacts)
                {
                    projection.Segment(contact.PointA, Offset(contact.PointA, contact.Normal, .35f), RGBA(255, 165, 77), true);
                }
            }
        }
        if (vertices.empty())
        {
            return;
        }
        auto& output = *GetHost().Presentation;
        if (!white)
        {
            white = output.CreateNativeImage(1, 1);
            if (!white)
            {
                return;
            }
            constexpr std::uint32_t Pixel = 0xFFFFFFFF;
            output.UpdateNativeImage(white, std::as_bytes(std::span(&Pixel, 1)), sizeof(Pixel));
        }
        const auto batch = std::span(vertices);
        if (geometry)
            output.DrawNative(white, batch.first(geometry), { 0.f, 0.f, width, height }, foundry::host::nv2a::NativeDepth::Write);
        if (geometry < batch.size())
            output.DrawNative(white, batch.subspan(geometry), { 0.f, 0.f, width, height }, foundry::host::nv2a::NativeDepth::Test);
    }
}
