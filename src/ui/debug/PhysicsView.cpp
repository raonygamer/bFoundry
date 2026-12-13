#include <foundry/ui/debug/PhysicsView.hpp>
#include <foundry/ui/scene/Painter.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace foundry::ui::debug
{
    namespace
    {
        using namespace scene;

        constexpr auto Mint = RGBA(144, 202, 170);  ///< Body and joint colour.
        constexpr auto Amber = RGBA(255, 190, 109); ///< Contact normal and point colour.
        constexpr auto White = RGBA(238, 243, 239); ///< Current values.
        constexpr float RowHeight = 23.f;           ///< Distance between table records.
        constexpr float Start = 76.f;               ///< Space for headings.

        /// @param height Available logical height.
        /// @return Complete rows below the heading.
        std::size_t Capacity(float height)
        {
            return static_cast<std::size_t>(std::max(0.f, (height - Start) / RowHeight));
        }

        /// @param value World vector or step displacement.
        /// @return Magnitude in title units.
        float Magnitude(const black::Vector3& value)
        {
            return std::hypot(value[0], value[1], value[2]);
        }

        /// @param position Pair of projected coordinates.
        /// @return Whether it is safe to transform them into vertices.
        bool Finite(Point position)
        {
            return std::isfinite(position.X) && std::isfinite(position.Y);
        }
    }

    std::size_t PhysicsView::Count() const
    {
        if (!Step)
        {
            return 0;
        }
        switch (Showing)
        {
        case Table::Bodies:
            return Step->Bodies.size();
        case Table::Contacts:
            return Step->Contacts.size();
        case Table::Joints:
            return Step->Joints.size();
        }
        return 0;
    }

    void PhysicsView::Scroll(float wheel, Point size)
    {
        const auto capacity = Capacity(size.Y);
        const auto count = Count();
        First = static_cast<std::size_t>(std::clamp(static_cast<float>(First) - wheel * 3.f, 0.f, count > capacity ? static_cast<float>(count - capacity) : 0.f));
    }

    std::string PhysicsView::Row(std::size_t index) const
    {
        switch (Showing)
        {
        case Table::Bodies: {
            const auto& body = Step->Bodies[index];
            const auto& p = body.Position;
            return std::format("{:08X}  {:4}  {:8.2f} {:8.2f} {:8.2f}   {:9.5f} {:9.5f}", body.Address, body.ID, p[0], p[1], p[2], Magnitude(body.Linear), Magnitude(body.Angular));
        }
        case Table::Contacts: {
            const auto& contact = Step->Contacts[index];
            const auto& n = contact.Normal;
            return std::format("{:08X}  {:08X}     {:6.3f} {:6.3f} {:6.3f}    {:9.5f}", contact.A, contact.B, n[0], n[1], n[2], Magnitude(contact.Relative));
        }
        case Table::Joints: {
            const auto& joint = Step->Joints[index];
            return std::format("{:08X}  <->  {:08X}    {:7.3f}  {:7.3f}  {:7.3f}", joint.A, joint.B, joint.PositionA[0], joint.PositionA[1], joint.PositionA[2]);
        }
        }
        return {};
    }

    void PhysicsView::Draw(Painter& painter, Point size) const
    {
        const auto label = [&](Point at, std::string_view text, Colour colour = Mint)
        {
            painter.Text(text, at, 16.f, colour, TextAlign::Left, false, Font);
        };
        if (!Step)
        {
            label({ 0, 12 }, "Start recording in a mission to see the solver.");
            return;
        }
        const bool narrow = size.X < 880.f;
        const float width = narrow ? size.X : size.X * .43f;
        const auto projection = Rect{ 0.f, Start, width, size.Y - Start - 4.f };
        label({ 0, 4 }, std::format("STEP {}    {:.3f} ms    {} PAIRS    {} CONTACTS", Step->Sequence, Step->Seconds * 1000.f, Step->Candidates, Step->ContactCount), White);
        label({ 0, 29 }, std::format("{} ACTIVE    {} JOINTS    REST {:.3g}    GRAVITY Y {:.3f}", Step->BodyCount, Step->JointCount, Step->RestLimit, Step->Gravity[1]));
        Project(painter, projection);
        label({ 10.f, Start + 6.f }, Side ? "Z / Y" : "X / Y");
        label({ width - 132.f, Start + 6.f }, "+ CONTACT", Amber);
        if (narrow)
        {
            return;
        }
        const float x = width + 20.f;
        const auto last = std::min(Count(), First + Capacity(size.Y));
        painter.PushClip({ x, 0, size.X - x, size.Y });
        label({ x, 4 }, std::format("WORLD {:08X}   FIXED {:08X}    {}-{} / {}", Step->World, Step->Fixed, last ? First + 1 : 0, last, Count()), White);
        switch (Showing)
        {
        case Table::Bodies:
            label({ x, 41 }, "BODY        ID         X        Y        Z      MOVE      TURN");
            break;
        case Table::Contacts:
            label({ x, 41 }, "BODY A    BODY B         NX     NY     NZ        RELATIVE");
            break;
        case Table::Joints:
            label({ x, 41 }, "BODY A         BODY B             AX       AY       AZ");
            break;
        }
        for (auto i = First; i < last; i++)
        {
            label({ x, Start + static_cast<float>(i - First) * RowHeight }, Row(i), White);
        }
        painter.PopClip();
    }

    void PhysicsView::Project(Painter& painter, Rect bounds) const
    {
        painter.Rectangle(bounds, RGBA(3, 10, 9));
        const auto position = [this](const black::Vector3& p)
        {
            return Point{ p[Side ? 2 : 0], -p[1] };
        };
        Point low;
        Point high;
        bool placed = false;
        auto include = [&](const black::Vector3& origin)
        {
            const auto p = position(origin);
            if (!Finite(p))
            {
                return;
            }
            if (!placed)
            {
                low = high = p;
                placed = true;
            }
            low.X = std::min(low.X, p.X);
            low.Y = std::min(low.Y, p.Y);
            high.X = std::max(high.X, p.X);
            high.Y = std::max(high.Y, p.Y);
        };
        for (const auto& joint : Step->Joints)
        {
            include(joint.PositionA);
            include(joint.PositionB);
        }
        if (Showing != Table::Joints)
        {
            for (const auto& body : Step->Bodies)
            {
                include(body.Position);
            }
        }
        if (!placed)
        {
            return;
        }
        const float scale = std::min((bounds.Width - 64.f) / std::max(high.X - low.X, 1.f), (bounds.Height - 64.f) / std::max(high.Y - low.Y, 1.f));
        const auto project = [&](const black::Vector3& v)
        {
            return bounds.GetCentre() + (position(v) - (high + low) * .5f) * scale;
        };
        painter.PushClip(bounds);
        for (const auto& joint : Step->Joints)
        {
            const auto from = project(joint.PositionA);
            const auto to = project(joint.PositionB);
            if (Finite(from) && Finite(to))
            {
                painter.Line(from, to, Mint, 2.f);
                painter.Rectangle({ from.X - 3.f, from.Y - 3.f, 6.f, 6.f }, Mint);
                painter.Rectangle({ to.X - 3.f, to.Y - 3.f, 6.f, 6.f }, Mint);
            }
        }
        for (const auto& body : Step->Bodies)
        {
            const auto p = project(body.Position);
            if (Finite(p))
            {
                painter.Rectangle({ p.X - 3.f, p.Y - 3.f, 6.f, 6.f }, White);
            }
        }
        for (const auto& contact : Step->Contacts)
        {
            const auto p = project(contact.PointA);
            const auto n = position(contact.Normal);
            if (Finite(p) && Finite(n))
            {
                painter.Line(p, p + n * 18.f, Amber, 1.5f);
                painter.Rectangle({ p.X - 4.f, p.Y - 1.f, 8.f, 2.f }, Amber);
                painter.Rectangle({ p.X - 1.f, p.Y - 4.f, 2.f, 8.f }, Amber);
            }
        }
        painter.PopClip();
    }
}
