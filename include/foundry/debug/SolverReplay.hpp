#pragma once

#include <foundry/debug/SolverCapture.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/fixes/JointPreparation.hpp>

#include <optional>
#include <span>

namespace foundry::debug
{
    /// Controlled changes to the recorded solve. Omitted selections keep their original list order.
    struct ReplayOptions
    {
        std::optional<std::vector<std::uint32_t>> Contacts; ///< Zero-based raw row indices. Empty selects none.
        std::optional<std::vector<std::uint32_t>> Joints;   ///< Zero-based link indices. Empty selects none.
        std::optional<std::uint32_t> Iterations;            ///< Replacement pass count.
        std::optional<std::uint32_t> Island;                ///< Body whose connected active component should be simulated.
        std::optional<bool> Split;                          ///< Override the recorded solver for the experiment only.
        float Friction = 1.f;                               ///< Multiplier for static and sliding friction.
        float Penetration = 1.f;                            ///< Fraction of positive separation correction retained.
        float Damping = 1.f;                                ///< Multiplier for the fractions lost per retail step.
        bool AngularLimits = true;                          ///< Retain the angular contribution of the link solver.
        bool UniqueContacts = false;                        ///< Keep the first occurrence of each identical ordered contact.
    };

    /// Measurements from one update of the replay, expressed in world units.
    struct ReplayMetrics
    {
        std::uint32_t Index = 0;                  ///< Zero-based update number.
        std::uint32_t Contacts = 0;               ///< Number of contact rows solved.
        std::uint32_t Joints = 0;                 ///< Number of joint rows solved.
        float Seconds = 0.f;                      ///< Duration of this step.
        double Time = 0.;                         ///< Elapsed simulation time after integration.
        double LinearEnergy = 0.;                 ///< Translational kinetic energy after damping.
        double AngularEnergy = 0.;                ///< Rotational kinetic energy in principal axes.
        double VerticalSpeed = 0.;                ///< Mass-weighted vertical speed after damping.
        double Height = 0.;                       ///< Mass-weighted height after integration.
        double PeakSpin = 0.;                     ///< Largest angular speed in radians per second.
        double Penetration = 0.;                  ///< Largest incoming projected overlap in metres.
        double AnchorGap = 0.;                    ///< Largest incoming distance between connected anchors in metres.
        double LinearChange = 0.;                 ///< Largest linear response change on the last pass, in metres per second.
        double AngularChange = 0.;                ///< Largest angular response change on the last pass, in radians per second.
        std::uint32_t ResponseDifferences = 0;    ///< Bodies differing from the recording on step zero.
        std::uint32_t IntegrationDifferences = 0; ///< Integrated states differing on step zero.
    };

    /// Offline solver with private mutable state. Later steps transport captured anchors without new collision queries.
    class FOUNDRY_API SolverReplay
    {
    public:
        /// @param capture Input and live references, owned by the replay.
        /// @param options Row selection and independent controls.
        explicit SolverReplay(SolverCapture capture, const ReplayOptions& options = {});

        /// @param seconds Override the recorded step and apply frame-time scaling. Empty uses recorded timing.
        /// @return Post-integration measurements. Throws for an invalid timestep or a divergent simulation.
        ReplayMetrics Step(std::optional<float> seconds = std::nullopt);

        /// @param id Recorded response slot.
        /// @return Body after the most recent integration.
        const black::PhysicsBody& GetBody(std::uint32_t id) const;

        /// @return Contact feedback in solve order, valid until the next step.
        std::span<const black::ContactConstraint> GetContacts() const noexcept;
        /// @return Joint feedback in solve order, valid until the next step.
        std::span<const black::JointConstraint> GetJoints() const noexcept;

    private:
        /// Marks the active component before individual row selection.
        /// @param root ID of the participating body.
        /// @return One bit per slot, without crossing static geometry.
        std::vector<bool> Island(std::uint32_t root) const;
        /// Rebuilds the selected contact rows from the captured manifold.
        /// @param metrics Receives maximum input penetration.
        /// @param share Duration in console steps for split impulses, absent for original rows.
        void PrepareContacts(ReplayMetrics& metrics, std::optional<float> share);
        /// Rebuilds the link rows at the current poses.
        /// @param metrics Receives maximum anchor gap.
        /// @param share Fraction of a console step, or empty for original timing.
        void PrepareJoints(ReplayMetrics& metrics, std::optional<float> share);
        /// Solves all selected rows and measures the change on the final iteration.
        /// @param metrics Receives convergence and first-step diagnostics.
        void Solve(ReplayMetrics& metrics);
        /// Advances active bodies and measures the resulting motion.
        /// @param metrics Receives energy, height and velocity measurements.
        /// @param share Fraction of a console step.
        /// @param ticks Whole retail intervals to count toward rest.
        void Integrate(ReplayMetrics& metrics, float share, std::uint8_t ticks);

        SolverCapture recording;                         ///< Initial poses and filtered input rows.
        black::PhysicsWorld world = {};                  ///< Timing, gravity and sleep data only.
        std::vector<black::PhysicsBody> bodies;          ///< Mutable body states indexed by response ID.
        std::vector<std::size_t> indices;                ///< Response ID to recorded body index.
        std::vector<black::BodyResponse> responses;      ///< Cleared on integration.
        std::vector<black::BodyResponse> previous;       ///< Baseline for the final pass.
        std::vector<black::ContactConstraint> contacts;  ///< Contact scratch reused every update.
        std::vector<black::JointConstraint> joints;      ///< Link scratch reused every update.
        std::vector<fixes::JointCorrection> corrections; ///< Independent pose constraints, one per active link.
        bool finiteRotation;                             ///< Use finite angles when explicitly testing the split solver or replaying a matching capture.
        bool split;                                      ///< Whether to use separate pose and velocity solves.
        float penetration;                               ///< Overlap correction retained.
        bool angularLimits;                              ///< Whether angular constraint impulses are enabled.
        fixes::FrameCounter restSteps;                   ///< Fractional steps since the replay started.
        std::uint32_t index = 0;                         ///< Next step number.
        double time = 0.;                                ///< Time advanced so far.
    };
}
