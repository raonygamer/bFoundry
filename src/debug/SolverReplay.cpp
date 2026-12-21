#include <foundry/debug/SolverReplay.hpp>

#include <foundry/fixes/BodyIntegrator.hpp>
#include <foundry/fixes/ConstraintSolver.hpp>
#include <foundry/fixes/ContactPreparation.hpp>
#include <foundry/fixes/JointPreparation.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace foundry::debug
{
    namespace
    {
        using black::PhysicsBody;
        using black::Vector3;

        /// Index reserved for an absent response slot.
        constexpr auto Missing = std::numeric_limits<std::size_t>::max();

        /// @tparam T Captured contact or link.
        /// @param rows Rows in title order.
        /// @param selection Indices to retain. An absent selection leaves every row in place.
        template <typename T>
        void Select(std::vector<T>& rows, const std::optional<std::vector<std::uint32_t>>& selection)
        {
            if (!selection)
                return;
            std::vector<bool> keep(rows.size());
            for (const auto i : *selection)
            {
                if (i >= rows.size())
                    throw std::out_of_range("constraint index");
                keep[i] = true;
            }
            std::size_t count = 0;
            for (std::size_t i = 0; i < rows.size(); ++i)
            {
                if (keep[i])
                    rows[count++] = rows[i];
            }
            rows.resize(count);
        }

        /// @param a Earlier point.
        /// @param b Candidate repeat.
        /// @return True only for the same ordered bodies and identical 96-byte input, excluding scratch.
        bool SameContact(const CapturedContact& a, const CapturedContact& b)
        {
            return a.A == b.A && a.B == b.B && !std::memcmp(&a.Point, &b.Point, offsetof(black::PhysicsContact, Unknown60));
        }

        /// @param a First set of components.
        /// @param b Second set of components.
        /// @return First minus second.
        Vector3 Difference(const Vector3& a, const Vector3& b)
        {
            return { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
        }

        /// @param a Input vector.
        /// @param b Projection axis.
        /// @return Signed projection.
        float Dot(const Vector3& a, const Vector3& b)
        {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        }

        /// @param point Original world contact.
        /// @param source Recorded pose.
        /// @param body Current pose.
        /// @return The same material point in the new pose.
        Vector3 Transport(const Vector3& point, const PhysicsBody& source, const PhysicsBody& body)
        {
            const auto offset = Difference(point, source.Position);
            const float x = Dot(source.AxisX, offset);
            const float y = Dot(source.AxisY, offset);
            const float z = Dot(source.AxisZ, offset);
            Vector3 result;
            for (std::size_t i = 0; i < 3; ++i)
                result[i] = body.Position[i] + (x * body.AxisX[i] + y * body.AxisY[i] + z * body.AxisZ[i]);
            return result;
        }

        /// @param body Body carrying the contact.
        /// @param point Contact in world space.
        /// @return Rotation-induced displacement before external forces.
        Vector3 Spin(const PhysicsBody& body, const Vector3& point)
        {
            const auto [x, y, z] = Difference(point, body.Position);
            const auto [i, j, k] = body.Angular;
            return { j * z - k * y, k * x - i * z, i * y - j * x };
        }

        /// @param a Recorded state.
        /// @param b Replayed state.
        /// @return Equality of all integration outputs, ignoring padding and game pointers.
        bool SameState(const PhysicsBody& a, const PhysicsBody& b)
        {
            return a.Position == b.Position && a.Orientation == b.Orientation && a.Linear == b.Linear && a.Angular == b.Angular &&
                   a.AxisX == b.AxisX && a.AxisY == b.AxisY && a.AxisZ == b.AxisZ && a.InverseMass == b.InverseMass &&
                   a.InverseInertiaX == b.InverseInertiaX && a.InverseInertiaTail == b.InverseInertiaTail &&
                   a.Impulse == b.Impulse && a.Motion == b.Motion && a.ImpulseSquared == b.ImpulseSquared && a.RestCount == b.RestCount;
        }
    }

    SolverReplay::SolverReplay(SolverCapture capture, const ReplayOptions& options) :
        recording(std::move(capture)),
        finiteRotation(options.Split.value_or(recording.FiniteRotation)),
        split(options.Split.value_or(recording.Split)),
        penetration(options.Penetration),
        angularLimits(options.AngularLimits)
    {
        if (!(recording.Seconds > 0.f && recording.Share > 0.f && recording.Seconds <= 1.f && recording.Share <= fixes::FrameClock::MaximumSteps) || recording.Bodies.empty() ||
            recording.Bodies.size() > SolverCapture::BodyLimit || recording.Contacts.size() > SolverCapture::RowLimit || recording.Joints.size() > SolverCapture::RowLimit)
            throw std::invalid_argument("capture bounds");
        if (!(penetration >= 0.f && penetration <= 1.f && options.Friction >= 0.f && options.Friction <= 100.f && options.Damping >= 0.f && options.Damping <= 100.f))
            throw std::invalid_argument("correction or material factor");
        world.Step = recording.Seconds;
        world.Gravity = recording.Gravity;
        world.GravityStep = recording.GravityStep;
        world.RestLimit = recording.RestLimit;
        world.RestSteps = recording.RestSteps;
        world.Iterations = options.Iterations.value_or(recording.Iterations);
        if (!world.Iterations || world.Iterations > 4096)
            throw std::invalid_argument("iteration count");

        std::size_t size = 0;
        for (const auto& item : recording.Bodies)
        {
            if (item.State.ID >= SolverCapture::BodyLimit)
                throw std::out_of_range("response slot");
            size = std::max(size, static_cast<std::size_t>(item.State.ID) + 1);
        }
        indices.resize(size, Missing);
        bodies.resize(size);
        responses.resize(size);
        previous.resize(size);
        for (std::size_t i = 0; i < recording.Bodies.size(); ++i)
        {
            auto& item = recording.Bodies[i];
            const auto id = item.State.ID;
            if (indices[id] != Missing)
                throw std::invalid_argument("duplicate response slot");
            indices[id] = i;
            bodies[id] = item.State;
            responses[id] = item.Initial;
            if (options.Damping != 1.f)
            {
                item.Properties.LinearDamping = std::clamp(item.Properties.LinearDamping * options.Damping, 0.f, 1.f);
                item.Properties.AngularDamping = std::clamp(item.Properties.AngularDamping * options.Damping, 0.f, 1.f);
            }
        }
        const auto included = options.Island ? Island(*options.Island) : std::vector<bool>();
        Select(recording.Contacts, options.Contacts);
        Select(recording.Joints, options.Joints);
        if (options.Island)
        {
            const auto outside = [&](const auto& row)
            {
                return !included[row.A] && !included[row.B];
            };
            std::erase_if(recording.Contacts, outside);
            std::erase_if(recording.Joints, outside);
            for (auto& item : recording.Bodies)
            {
                if (item.Active && !included[item.State.ID])
                {
                    item.Active = false;
                    indices[item.State.ID] = Missing;
                }
            }
        }
        if (options.UniqueContacts)
        {
            auto out = recording.Contacts.begin();
            for (const auto& row : recording.Contacts)
            {
                if (std::none_of(recording.Contacts.begin(), out, [&](const CapturedContact& prior)
                {
                    return SameContact(prior, row);
                }))
                    *out++ = row;
            }
            recording.Contacts.erase(out, recording.Contacts.end());
        }
        for (auto& sample : recording.Contacts)
        {
            GetBody(sample.A);
            GetBody(sample.B);
            sample.Point.StaticFriction *= options.Friction;
            sample.Point.SlidingFriction *= options.Friction;
        }
        for (const auto& link : recording.Joints)
        {
            GetBody(link.A);
            GetBody(link.B);
        }
        contacts.reserve(recording.Contacts.size());
        joints.reserve(recording.Joints.size());
        if (split)
            corrections.resize(recording.Joints.size());
    }

    std::vector<bool> SolverReplay::Island(std::uint32_t root) const
    {
        const auto active = [&](std::uint32_t id)
        {
            GetBody(id);
            return recording.Bodies[indices[id]].Active;
        };
        if (!active(root))
            throw std::invalid_argument("island root must be active");
        std::vector<std::vector<std::uint32_t>> adjacent(indices.size());
        const auto connect = [&](std::uint32_t a, std::uint32_t b)
        {
            const bool first = active(a);
            const bool second = active(b);
            if (first && second)
            {
                adjacent[a].push_back(b);
                adjacent[b].push_back(a);
            }
        };
        for (const auto& contact : recording.Contacts)
            connect(contact.A, contact.B);
        for (const auto& link : recording.Joints)
            connect(link.A, link.B);
        std::vector<bool> included(indices.size());
        std::vector<std::uint32_t> pending = { root };
        included[root] = true;
        while (!pending.empty())
        {
            const auto id = pending.back();
            pending.pop_back();
            for (const auto other : adjacent[id])
            {
                if (!included[other])
                {
                    included[other] = true;
                    pending.push_back(other);
                }
            }
        }
        return included;
    }

    const black::PhysicsBody& SolverReplay::GetBody(std::uint32_t id) const
    {
        if (id >= indices.size() || indices[id] == Missing)
            throw std::out_of_range("unresolved body");
        return bodies[id];
    }

    std::span<const black::ContactConstraint> SolverReplay::GetContacts() const noexcept
    {
        return contacts;
    }

    std::span<const black::JointConstraint> SolverReplay::GetJoints() const noexcept
    {
        return joints;
    }

    void SolverReplay::PrepareContacts(ReplayMetrics& metrics, std::optional<float> share)
    {
        contacts.clear();
        for (const auto& sample : recording.Contacts)
        {
            const auto& a = bodies[sample.A];
            const auto& b = bodies[sample.B];
            auto point = sample.Point;
            if (index)
            {
                const auto& first = recording.Bodies[indices[sample.A]];
                const auto& second = recording.Bodies[indices[sample.B]];
                if (first.Active)
                    point.PointA = Transport(point.PointA, first.State, a);
                if (second.Active)
                    point.PointB = Transport(point.PointB, second.State, b);
            }
            if (index || world.Step != recording.Seconds)
            {
                const auto spin = Difference(Spin(b, point.PointB), Spin(a, point.PointA));
                for (std::size_t i = 0; i < 3; ++i)
                    point.Relative[i] = spin[i] + (b.Linear[i] - a.Linear[i]);
            }
            const double overlap = Dot(Difference(point.PointB, point.PointA), point.Normal);
            metrics.Penetration = std::max(metrics.Penetration, overlap);
            auto& row = contacts.emplace_back(fixes::PrepareContact(point, a, b, share, share && *share > 1.f ? world.GravityStep[1] : 0.f));
            if (penetration != 1.f && row.Target[3] > 0.f)
            {
                const float reduced = row.Target[3] * penetration;
                if (!split)
                    row.Target[0] -= row.Target[3] - reduced;
                row.Target[3] = reduced;
            }
        }
        metrics.Contacts = static_cast<std::uint32_t>(contacts.size());
    }

    void SolverReplay::PrepareJoints(ReplayMetrics& metrics, std::optional<float> share)
    {
        joints.clear();
        for (const auto& link : recording.Joints)
        {
            const auto& a = bodies[link.A];
            const auto& b = bodies[link.B];
            if (!((a.Flags | b.Flags) & 4))
                continue;
            auto* const correction = split ? &corrections[joints.size()] : nullptr;
            const auto coordinates = fixes::JointCoordinates::Compute(a, b, link.Frames, link.Limits, share, correction, finiteRotation);
            Vector3 distance;
            for (std::size_t i = 0; i < 3; ++i)
                distance[i] = (b.Position[i] + coordinates.OffsetB[i]) - (a.Position[i] + coordinates.OffsetA[i]);
            metrics.AnchorGap = std::max(metrics.AnchorGap, std::sqrt(static_cast<double>(Dot(distance, distance))));
            auto& row = joints.emplace_back();
            coordinates.Write(row, a, b, nullptr, link.Flags, correction);
            if (!angularLimits)
            {
                // The fourth lanes still hold the upper bounds for translation.
                for (auto& column : row.Projection)
                    std::fill_n(column.Angular.begin(), 3, 0.f);
                if (correction)
                    correction->AngularLow = correction->AngularHigh = {};
                row.AngularBounds = {};
                row.LinearImpulse[3] = row.AngularImpulse[3] = 0.f;
            }
        }
        metrics.Joints = static_cast<std::uint32_t>(joints.size());
    }

    void SolverReplay::Solve(ReplayMetrics& metrics)
    {
        const auto solve = [this](std::uint32_t passes)
        {
            if (split)
                fixes::SolveSplitConstraints(responses.data(), contacts, joints, std::span(corrections).first(joints.size()), passes);
            else
                fixes::SolveConstraints(responses.data(), contacts, joints, passes);
        };
        if (world.Iterations > 1)
            solve(world.Iterations - 1);
        for (const auto& item : recording.Bodies)
            previous[item.State.ID] = responses[item.State.ID];
        solve(1);
        const double rate = 1. / world.Step;
        for (const auto& item : recording.Bodies)
        {
            if (!item.Active)
                continue;
            const auto id = item.State.ID;
            const auto& response = responses[id];
            if (!index && std::memcmp(&response, &item.Solved, sizeof(response)))
                ++metrics.ResponseDifferences;
            for (std::size_t i = 0; i < 3; ++i)
            {
                metrics.LinearChange = std::max(metrics.LinearChange, std::abs(response.Linear[i] - previous[id].Linear[i]) * rate);
                metrics.AngularChange = std::max(metrics.AngularChange, std::abs(response.Angular[i] - previous[id].Angular[i]) * rate);
            }
        }
    }

    void SolverReplay::Integrate(ReplayMetrics& metrics, float share, std::uint8_t ticks)
    {
        const fixes::BodyIntegrator integrator = { world, share, ticks, recording.SampleRest };
        const double rate = 1. / world.Step;
        double mass = 0.;
        for (const auto& item : recording.Bodies)
        {
            if (!item.Active)
                continue;
            auto& body = bodies[item.State.ID];
            integrator.Integrate(body, responses[body.ID], item.Properties);
            if (!index && !SameState(item.Integrated, body))
                ++metrics.IntegrationDifferences;
            if (!(body.InverseMass > 0.f))
                continue;
            const double weight = 1. / body.InverseMass;
            mass += weight;
            metrics.Height += weight * body.Position[1];
            metrics.VerticalSpeed += weight * body.Linear[1] * rate;
            metrics.LinearEnergy += 0.5 * weight * Dot(body.Linear, body.Linear) * rate * rate;
            const double spin = std::sqrt(static_cast<double>(Dot(body.Angular, body.Angular))) * rate;
            metrics.PeakSpin = std::max(metrics.PeakSpin, spin);
            const std::array axes = { body.AxisX, body.AxisY, body.AxisZ };
            for (std::size_t i = 0; i < 3; ++i)
            {
                const double omega = Dot(body.Angular, axes[i]) * rate;
                const float inverse = item.Properties.InverseInertia[i];
                if (inverse > 0.f)
                    metrics.AngularEnergy += 0.5 * omega * omega / inverse;
            }
        }
        if (mass > 0.)
        {
            metrics.Height /= mass;
            metrics.VerticalSpeed /= mass;
        }
        if (!std::isfinite(metrics.LinearEnergy + metrics.AngularEnergy + metrics.Height + metrics.VerticalSpeed))
            throw std::runtime_error("non-finite replay state");
    }

    ReplayMetrics SolverReplay::Step(std::optional<float> seconds)
    {
        const bool adjusted = seconds.has_value() || recording.FrameTime;
        const float duration = seconds.value_or(recording.Seconds);
        const float share = seconds ? duration / (recording.Seconds / recording.Share) : recording.Share;
        if (!(duration > 0.f && share > 0.f && share <= fixes::FrameClock::MaximumSteps))
            throw std::invalid_argument("step outside frame clock bounds");
        const bool rescale = world.Step != duration;
        // Captures start after prediction. On a rate change put gravity back in
        // Impulse so it scales with duration squared, unlike the carried velocity.
        const bool predicted = !index && recording.FrameTime && recording.Share > 1.f;
        const bool predict = share > 1.f && !predicted;
        if (rescale || predict)
        {
            const float ratio = duration / world.Step;
            for (const auto& item : recording.Bodies)
            {
                if (!item.Active)
                    continue;
                auto& body = bodies[item.State.ID];
                if (predicted)
                {
                    for (std::size_t i = 0; i < 3; ++i)
                    {
                        body.Linear[i] -= world.GravityStep[i];
                        body.Impulse[i] += world.GravityStep[i];
                    }
                }
                if (rescale)
                    body.Rescale(ratio, world.GravityStep);
                if (share > 1.f)
                    body.PredictMotion();
            }
        }
        if (rescale)
        {
            world.Step = duration;
            for (std::size_t i = 0; i < 4; ++i)
                world.GravityStep[i] = world.Gravity[i] * duration * duration;
            const float scale = share / recording.Share;
            world.RestLimit = recording.RestLimit * scale * scale;
        }

        ReplayMetrics metrics = {};
        metrics.Index = index;
        metrics.Seconds = duration;
        metrics.Time = time + duration;
        PrepareContacts(metrics, split ? std::optional<float>(share) : std::nullopt);
        PrepareJoints(metrics, (split || adjusted) ? std::optional<float>(share) : std::nullopt);
        Solve(metrics);
        const auto ticks = restSteps.Advance(share);
        Integrate(metrics, share, !index && !seconds ? recording.RestTicks : ticks);
        time = metrics.Time;
        ++index;
        return metrics;
    }
}
