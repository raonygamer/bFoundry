#pragma once

#include <foundry/black/Constraints.hpp>

#include <nlohmann/json_fwd.hpp>

#include <vector>

namespace foundry::debug
{
    /// One response slot. Only participating bodies are integrated after solving.
    struct CapturedBody
    {
        black::PhysicsBody State = {};         ///< Initial pose and motion, detached from the title's lists.
        black::BodyProperties Properties = {}; ///< Coefficients on the active list.
        black::BodyResponse Initial = {};      ///< Accumulator before solving.
        black::BodyResponse Solved = {};       ///< Observed accumulator before integration clears it.
        black::PhysicsBody Integrated = {};    ///< Observed pose after integration.
        bool Active = false;                   ///< True for members of the list consumed by the integrator.
    };

    /// A contact in generation order, with stable response indices in place of live pointers.
    struct CapturedContact
    {
        std::uint32_t A;             ///< First body ID.
        std::uint32_t B;             ///< Second body ID.
        black::PhysicsContact Point; ///< Raw pair of surface points, directions, relative movement and material.
    };

    /// A link in list order before the joint builder compacts active pairs.
    struct CapturedJoint
    {
        std::uint32_t A;           ///< First body ID.
        std::uint32_t B;           ///< Second body ID.
        std::uint32_t Flags;       ///< Original link flags.
        black::JointFrames Frames; ///< Two local joint frames and the translation frame.
        black::JointLimits Limits; ///< Linear and angular parameters.
    };

    /// Independent record of one solver update. No field requires a mapped title for playback.
    struct FOUNDRY_API SolverCapture
    {
        static constexpr std::uint32_t BodyLimit = 4096; ///< Same bound as the world rescaling walk.
        static constexpr std::uint32_t RowLimit = 4096;  ///< Maximum accepted length of either constraint table.
        float Seconds;                                   ///< Duration of the recorded step.
        float Share;                                     ///< Fraction of a retail step used for motion limits.
        bool FrameTime;                                  ///< Whether to adapt the joint bounds.
        bool FiniteRotation = false;                     ///< Whether angular limit violations are solved along the rotation arc.
        bool Split = false;                              ///< Whether the solver corrected geometry independently of motion.
        bool SampleRest = false;                         ///< Whether motion history advances at the rest counter cadence.
        bool CountRest;                                  ///< Whether integration counts this update toward rest.
        black::Vector4 Gravity;                          ///< Acceleration in world coordinates.
        black::Vector4 GravityStep;                      ///< Displacement already included in incoming impulses.
        float RestLimit;                                 ///< Squared threshold for this step.
        std::uint32_t RestSteps;                         ///< Count at which a body is eligible to sleep.
        std::uint32_t Iterations;                        ///< Number of constraint passes requested by the world.
        std::vector<CapturedBody> Bodies;                ///< Active list followed by inactive endpoints in encounter order.
        std::vector<CapturedContact> Contacts;           ///< All raw contact rows, preserving multiplicity.
        std::vector<CapturedJoint> Joints;               ///< All links including inactive pairs.

        /// Copies live inputs while both the body lists and contact points are valid.
        ///
        /// @param world World immediately after contact generation.
        /// @return False for incomplete lists, unsupported sizes or inconsistent slots.
        bool Begin(const black::PhysicsWorld& world);

        /// Saves the solver reference before integration clears the pool.
        ///
        /// @param world World at 0x75696.
        void RecordResponses(const black::PhysicsWorld& world);

        /// Copies the integrated states in the same order as the initial body walk.
        ///
        /// @param world World at 0x7569D.
        /// @return Whether the body list still matches.
        bool Finish(const black::PhysicsWorld& world);

        /// @return Versioned, named fields without guest addresses or uninitialized scratch data.
        nlohmann::json Encode() const;

        /// @param data Saved capture from the debugger.
        /// @return Validated simulation input or an exception for incomplete or inconsistent data.
        static SolverCapture Decode(const nlohmann::json& data);
    };
}
