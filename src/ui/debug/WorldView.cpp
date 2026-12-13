#include <foundry/ui/debug/WorldView.hpp>

#include <foundry/black/Camera.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/debug/MissionTools.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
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

        /// View-space wireframe drawing. The game's right vector points toward negative screen X.
        struct Projection
        {
            Painter& Canvas;                  ///< Current frame recorder.
            const black::CameraMatrix& Basis; ///< Camera to world transform.
            Point Centre;                     ///< Principal point.
            float Focal;                      ///< Vertical focal length in canvas units.

            /// @param world World location.
            /// @return Coordinates aligned to the screen axes, with positive forward depth.
            Vector3 View(Vector3 world) const
            {
                const auto v = Offset(world, Basis.Position.Direction, -1.f);
                const auto dot = [&](const auto& axis)
                {
                    return std::inner_product(v.begin(), v.end(), axis.Direction.begin(), 0.f);
                };
                return { -dot(Basis.Right), -dot(Basis.Up), dot(Basis.Forward) };
            }

            /// @param view Point in front of the eye.
            /// @return Screen position.
            Point Screen(Vector3 view) const
            {
                return Centre + Point{ view[0], view[1] } * (Focal / view[2]);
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
                if (!clip(a[2] - .05f, b[2] - .05f))
                {
                    return;
                }
                for (const float sign : { -1.f, 1.f })
                {
                    if (!clip(Centre.X * a[2] + sign * Focal * a[0], Centre.X * b[2] + sign * Focal * b[0]) ||
                        !clip(Centre.Y * a[2] + sign * Focal * a[1], Centre.Y * b[2] + sign * Focal * b[1]))
                    {
                        return;
                    }
                }
                const Point first = Screen(a);
                const Point last = Screen(b);
                Canvas.Line(first, last, tint, arrow ? 2.f : 1.25f);
                if (arrow)
                {
                    const Point gap = last - first;
                    const float length = std::hypot(gap.X, gap.Y);
                    if (length > 4.f)
                    {
                        const Point along = gap * (std::min(8.f, length * .45f) / length);
                        const Point side = Point{ -along.Y, along.X } * .5f;
                        Canvas.Triangle(last, last - along + side, last - along - side, tint);
                    }
                }
            }

            /// @param box Live pose and dimensions.
            /// @param selected Emphasise the active fixture.
            void Box(const foundry::debug::BoxState& box, bool selected) const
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
                    for (int i = -12; i <= 12; ++i)
                    {
                        const float d = static_cast<float>(i);
                        const auto colour = i % 4 ? RGBA(101, 163, 151, 148) : RGBA(153, 226, 195, 217);
                        Segment(world({ d, half[1], -half[2] }), world({ d, half[1], half[2] }), colour);
                        Segment(world({ -half[0], half[1], d }), world({ half[0], half[1], d }), colour);
                    }
                }
                const auto tint = box.Fixed ? RGBA(127, 210, 230) : RGBA(246, 198, 122);
                std::array<Vector3, 8> corners;
                for (unsigned i = 0; i < 8; ++i)
                {
                    corners[i] = world({ i & 1 ? half[0] : -half[0], i & 2 ? half[1] : -half[1], i & 4 ? half[2] : -half[2] });
                    for (unsigned bit : { 1u, 2u, 4u })
                    {
                        if (i & bit)
                            Segment(corners[i ^ bit], corners[i], selected ? RGBA(255, 143, 207) : tint);
                    }
                }
            }
        };
    }

    void WorldView::Draw(Painter& painter, Point size) const
    {
        const auto* camera = black::Camera::Current ? black::Camera::Get() : nullptr;
        const auto* display = black::Display::Current ? black::Display::Get() : nullptr;
        if (!camera || !camera->Active || !display || display->Camera.Target.Get() != &camera->View || !foundry::debug::PlayerDirector::GetPlayer())
        {
            return;
        }
        const auto* frame = display->Camera.GetFrame();
        if (!frame || !(camera->FieldOfView > 0.f && camera->FieldOfView < 180.f))
        {
            return;
        }
        const float tangent = std::tan(camera->FieldOfView * std::numbers::pi_v<float> / 360.f);
        const Projection projection = { painter, frame->Local, size * .5f, size.Y * .5f / tangent };
        for (const auto& box : Tools->GetScene().GetBoxes())
        {
            projection.Box(box, box.ID == Layers->Selected);
        }
        if (!Layers->Velocity && !Layers->Contacts && !Layers->Joints)
        {
            return;
        }
        const auto step = Tools->GetPhysics().GetStep(Layers->Ago);
        const auto* system = black::PhysicsSystem::Current ? black::PhysicsSystem::Get() : nullptr;
        if (!step || !system || !system->Active || step->World != system->Active->World.GetAddress())
        {
            return;
        }
        if (Layers->Velocity && step->Seconds > 0)
        {
            for (const auto& body : step->Bodies)
            {
                projection.Segment(body.Position, Offset(body.Position, body.Linear, .25f / step->Seconds), RGBA(90, 238, 179), true);
            }
        }
        if (Layers->Joints)
        {
            for (const auto& joint : step->Joints)
            {
                if (joint.A != step->Fixed && joint.B != step->Fixed)
                {
                    projection.Segment(joint.PositionA, joint.PositionB, RGBA(218, 137, 255));
                }
            }
        }
        if (Layers->Contacts)
        {
            for (const auto& contact : step->Contacts)
            {
                projection.Segment(contact.PointA, Offset(contact.PointA, contact.Normal, .35f), RGBA(255, 165, 77), true);
            }
        }
    }
}
