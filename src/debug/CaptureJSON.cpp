#include <foundry/debug/SolverCapture.hpp>
#include <foundry/fixes/FrameClock.hpp>

#include <nlohmann/json.hpp>

#include <bitset>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace foundry::debug
{
    namespace
    {
        using nlohmann::json;

        /// @param valid Expected condition for this field.
        /// @param field Name to report on error.
        void Require(bool valid, const char* field)
        {
            if (!valid)
                throw std::invalid_argument(field);
        }

        /// @param value JSON object containing the field.
        /// @param key Required unsigned integer.
        /// @return A word without wrapping or truncation.
        std::uint32_t Word(const json& value, const char* key)
        {
            const auto& number = value.at(key);
            Require(number.is_number_unsigned() && number.get<std::uint64_t>() <= UINT32_MAX, key);
            return number.get<std::uint32_t>();
        }

        /// @param number Scalar input.
        /// @param field Field containing this number.
        /// @return A finite single-precision value.
        float Scalar(const json& number, const char* field)
        {
            Require(number.is_number() && std::abs(number.get<double>()) <= std::numeric_limits<float>::max(), field);
            return number.get<float>();
        }

        /// @tparam Size Required number of lanes.
        /// @param object Record containing the vector.
        /// @param key Vector field.
        /// @return All components, preserving signed zero.
        template <std::size_t Size = 3>
        std::array<float, Size> Vector(const json& object, const char* key)
        {
            const auto& array = object.at(key);
            Require(array.is_array() && array.size() == Size, key);
            std::array<float, Size> result;
            for (std::size_t i = 0; i < Size; ++i)
                result[i] = Scalar(array[i], key);
            return result;
        }

        /// @param value Live or integrated body.
        /// @return Pose and motion fields, omitting list links, addresses and scratch words.
        json State(const black::PhysicsBody& value)
        {
            return {
                { "position", value.Position },
                { "orientation", value.Orientation },
                { "linear", value.Linear },
                { "angular", value.Angular },
                { "axis_x", value.AxisX },
                { "axis_y", value.AxisY },
                { "axis_z", value.AxisZ },
                { "inverse_mass", value.InverseMass },
                { "inertia_x", value.InverseInertiaX },
                { "inertia_tail", value.InverseInertiaTail },
                { "impulse", value.Impulse },
                { "motion", value.Motion },
                { "impulse_squared", value.ImpulseSquared },
                { "rest_count", value.RestCount },
            };
        }

        /// @param value Saved pose, inertia and motion.
        /// @param body Destination with its ID and flags already set.
        void ReadState(const json& value, black::PhysicsBody& body)
        {
            body.Position = Vector(value, "position");
            body.Orientation = Vector<4>(value, "orientation");
            body.Linear = Vector(value, "linear");
            body.Angular = Vector(value, "angular");
            body.AxisX = Vector(value, "axis_x");
            body.AxisY = Vector(value, "axis_y");
            body.AxisZ = Vector(value, "axis_z");
            body.InverseMass = Scalar(value.at("inverse_mass"), "inverse_mass");
            body.InverseInertiaX = Vector(value, "inertia_x");
            body.InverseInertiaTail = Vector(value, "inertia_tail");
            body.Impulse = Vector(value, "impulse");
            body.Motion = Vector(value, "motion");
            body.ImpulseSquared = Scalar(value.at("impulse_squared"), "impulse_squared");
            body.RestCount = Word(value, "rest_count");
        }

        /// @param value Accumulator for one body.
        /// @return All four solver vectors including their fourth lanes.
        json Response(const black::BodyResponse& value)
        {
            return { { "linear", value.Linear }, { "position", value.Position }, { "angular", value.Angular }, { "rotation", value.Rotation } };
        }

        /// @param value One saved accumulator.
        /// @return Accumulator in native solver order.
        black::BodyResponse ReadResponse(const json& value)
        {
            return { Vector<4>(value, "linear"), Vector<4>(value, "position"), Vector<4>(value, "angular"), Vector<4>(value, "rotation") };
        }

        /// @param input Record for one participating or fixed body.
        /// @return Body with no guest pointers.
        CapturedBody ReadBody(const json& input)
        {
            CapturedBody body = {};
            body.Active = input.at("active").get<bool>();
            body.State.ID = Word(input, "id");
            body.State.Flags = Word(input, "flags");
            ReadState(input.at("state"), body.State);
            if (body.Active)
            {
                body.Integrated.ID = body.State.ID;
                body.Integrated.Flags = body.State.Flags;
                ReadState(input.at("integrated"), body.Integrated);
                body.Initial = ReadResponse(input.at("initial"));
                body.Solved = ReadResponse(input.at("solved"));
                const auto& p = input.at("properties");
                auto& properties = body.Properties;
                properties.InverseInertia = Vector(p, "inverse_inertia");
                properties.InverseMass = Scalar(p.at("inverse_mass"), "inverse_mass");
                properties.AngularWeight = Scalar(p.at("angular_weight"), "angular_weight");
                properties.LinearLimit = Scalar(p.at("linear_limit"), "linear_limit");
                properties.AngularLimit = Scalar(p.at("angular_limit"), "angular_limit");
                properties.LinearDamping = Scalar(p.at("linear_damping"), "linear_damping");
                properties.AngularDamping = Scalar(p.at("angular_damping"), "angular_damping");
            }
            return body;
        }
    }

    nlohmann::json SolverCapture::Encode() const
    {
        json data = {
            { "version", 3u },
            { "finite_rotation", FiniteRotation },
            { "split_impulses", Split },
            { "seconds", Seconds },
            { "share", Share },
            { "frame_time", FrameTime },
            { "count_rest", RestTicks != 0 },
            { "rest_ticks", RestTicks },
            { "sample_rest", SampleRest },
            { "gravity", Gravity },
            { "gravity_step", GravityStep },
            { "rest_limit", RestLimit },
            { "rest_steps", RestSteps },
            { "iterations", Iterations },
            { "bodies", json::array() },
            { "contacts", json::array() },
            { "joints", json::array() },
        };
        for (const auto& sample : Bodies)
        {
            json body = { { "id", sample.State.ID }, { "flags", sample.State.Flags }, { "active", sample.Active }, { "state", State(sample.State) } };
            if (sample.Active)
            {
                const auto& p = sample.Properties;
                body["properties"] = {
                    { "inverse_inertia", p.InverseInertia },
                    { "inverse_mass", p.InverseMass },
                    { "angular_weight", p.AngularWeight },
                    { "linear_limit", p.LinearLimit },
                    { "angular_limit", p.AngularLimit },
                    { "linear_damping", p.LinearDamping },
                    { "angular_damping", p.AngularDamping },
                };
                body["initial"] = Response(sample.Initial);
                body["solved"] = Response(sample.Solved);
                body["integrated"] = State(sample.Integrated);
            }
            data["bodies"].push_back(std::move(body));
        }
        for (const auto& contact : Contacts)
        {
            const auto& p = contact.Point;
            data["contacts"].push_back({
                { "a", contact.A },
                { "b", contact.B },
                { "point_a", p.PointA },
                { "point_b", p.PointB },
                { "normal", p.Normal },
                { "tangent", p.Tangent },
                { "bitangent", p.Bitangent },
                { "relative", p.Relative },
                { "restitution", p.Restitution },
                { "static_friction", p.StaticFriction },
                { "sliding_friction", p.SlidingFriction },
                { "tag", p.Tag },
            });
        }
        for (const auto& joint : Joints)
        {
            const auto& f = joint.Frames;
            const auto& l = joint.Limits;
            data["joints"].push_back({
                { "a", joint.A },
                { "b", joint.B },
                { "flags", joint.Flags },
                { "linear", f.Linear },
                { "orientation_a", f.OrientationA },
                { "offset_a", f.OffsetA },
                { "orientation_b", f.OrientationB },
                { "offset_b", f.OffsetB },
                { "motion", l.Motion },
                { "separation", l.Separation },
                { "twist_step", l.TwistStep },
                { "swing_step", l.SwingStep },
                { "swing_cosine", l.SwingCosine },
                { "twist_cosine", l.TwistCosine },
                { "swing", l.Swing },
                { "twist", l.Twist },
            });
        }
        return data;
    }

    SolverCapture SolverCapture::Decode(const nlohmann::json& data)
    {
        const auto version = Word(data, "version");
        Require(version >= 1 && version <= 3, "version");
        SolverCapture result = {};
        result.Seconds = Scalar(data.at("seconds"), "seconds");
        result.Share = Scalar(data.at("share"), "share");
        Require(result.Seconds > 0.f && result.Share > 0.f, "duration");
        result.FrameTime = data.at("frame_time").get<bool>();
        result.Split = version >= 2 && data.at("split_impulses").get<bool>();
        result.FiniteRotation = version >= 3 && data.at("finite_rotation").get<bool>();
        Require(!result.FiniteRotation || result.Split, "finite_rotation");
        const auto ticks = data.contains("rest_ticks") ? Word(data, "rest_ticks") : static_cast<unsigned>(data.at("count_rest").get<bool>());
        Require(ticks <= fixes::FrameClock::MaximumSteps, "rest_ticks");
        result.RestTicks = static_cast<std::uint8_t>(ticks);
        result.SampleRest = version >= 3 && data.value("sample_rest", false);
        result.Gravity = Vector<4>(data, "gravity");
        result.GravityStep = Vector<4>(data, "gravity_step");
        result.RestLimit = Scalar(data.at("rest_limit"), "rest_limit");
        result.RestSteps = Word(data, "rest_steps");
        result.Iterations = Word(data, "iterations");
        Require(result.Iterations <= 4096, "iterations");
        const auto& bodies = data.at("bodies");
        const auto& contacts = data.at("contacts");
        const auto& joints = data.at("joints");
        Require(bodies.is_array() && !bodies.empty() && bodies.size() <= BodyLimit, "bodies");
        Require(contacts.is_array() && contacts.size() <= RowLimit, "contacts");
        Require(joints.is_array() && joints.size() <= RowLimit, "joints");
        std::bitset<BodyLimit> slots;
        for (const auto& input : bodies)
        {
            const auto& sample = result.Bodies.emplace_back(ReadBody(input));
            const auto id = sample.State.ID;
            Require(id < BodyLimit && !slots[id], "body id");
            slots.set(id);
        }
        const auto endpoint = [&](const json& input, const char* key)
        {
            const auto id = Word(input, key);
            Require(id < BodyLimit && slots[id], key);
            return id;
        };
        for (const auto& input : contacts)
        {
            auto& sample = result.Contacts.emplace_back();
            sample.A = endpoint(input, "a");
            sample.B = endpoint(input, "b");
            auto& point = sample.Point;
            point.PointA = Vector(input, "point_a");
            point.PointB = Vector(input, "point_b");
            point.Normal = Vector(input, "normal");
            point.Tangent = Vector(input, "tangent");
            point.Bitangent = Vector(input, "bitangent");
            point.Relative = Vector(input, "relative");
            point.Restitution = Scalar(input.at("restitution"), "restitution");
            point.StaticFriction = Scalar(input.at("static_friction"), "static_friction");
            point.SlidingFriction = Scalar(input.at("sliding_friction"), "sliding_friction");
            point.Tag = Word(input, "tag");
        }
        for (const auto& input : joints)
        {
            auto& sample = result.Joints.emplace_back();
            sample.A = endpoint(input, "a");
            sample.B = endpoint(input, "b");
            sample.Flags = Word(input, "flags");
            auto& frames = sample.Frames;
            frames.Linear = Vector<4>(input, "linear");
            frames.OrientationA = Vector<4>(input, "orientation_a");
            frames.OrientationB = Vector<4>(input, "orientation_b");
            frames.OffsetA = Vector<4>(input, "offset_a");
            frames.OffsetB = Vector<4>(input, "offset_b");
            auto& limits = sample.Limits;
            limits.Motion = Vector<4>(input, "motion");
            limits.Separation = Vector<4>(input, "separation");
            limits.TwistStep = Scalar(input.at("twist_step"), "twist_step");
            limits.SwingStep = Scalar(input.at("swing_step"), "swing_step");
            limits.SwingCosine = Scalar(input.at("swing_cosine"), "swing_cosine");
            limits.TwistCosine = Scalar(input.at("twist_cosine"), "twist_cosine");
            limits.Swing = Word(input, "swing");
            limits.Twist = Word(input, "twist");
        }
        return result;
    }
}
