#pragma once

#include <foundry/debug/SolverCapture.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>

#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace foundry::debug
{
    /// State of a body entering the solver. Addresses identify objects in this sample only.
    struct BodyState
    {
        bjit::guest::Address Address; ///< Guest address at capture time.
        std::uint32_t ID;             ///< Body identifier.
        std::uint32_t Flags;          ///< Solver flags before constraint generation.
        black::Vector3 Position;      ///< World position.
        black::Vector3 Linear;        ///< Linear movement per step.
        black::Vector3 Angular;       ///< Angular movement per step.
        black::Vector3 Impulse;       ///< Per-step impulse including gravity.
    };

    /// Captured joint with no live references to guest memory.
    struct JointState
    {
        bjit::guest::Address A;   ///< First body address.
        bjit::guest::Address B;   ///< Second body address.
        black::Vector3 PositionA; ///< Origin of A even when the body sleeps.
        black::Vector3 PositionB; ///< Origin of B even when the body sleeps.
    };

    /// World-space contact before the game reuses its storage as solver scratch.
    struct ContactState
    {
        bjit::guest::Address A;  ///< First body address.
        bjit::guest::Address B;  ///< Second body address.
        black::Vector3 PointA;   ///< Contact on A.
        black::Vector3 PointB;   ///< Contact on B.
        black::Vector3 Normal;   ///< Contact axis.
        black::Vector3 Relative; ///< Relative motion per solver step.
    };

    /// Solver inputs for one update, captured before integration.
    struct PhysicsStep
    {
        std::uint64_t Sequence;             ///< Monotonic update number within this runtime.
        bjit::guest::Address World;         ///< World observed in the update.
        bjit::guest::Address Fixed;         ///< Stationary collision body.
        float Seconds;                      ///< Step duration.
        float RestLimit;                    ///< Sleep threshold after any frame-time adjustment.
        black::Vector4 Gravity;             ///< World gravity.
        std::uint32_t Candidates;           ///< Broad-phase pairs.
        std::uint32_t ContactCount;         ///< Total emitted before the capture limit.
        std::uint32_t BodyCount;            ///< Total active bodies.
        std::uint32_t JointCount;           ///< Total links including sleeping ones.
        std::vector<BodyState> Bodies;      ///< Moving bodies in list order.
        std::vector<JointState> Joints;     ///< Joint graph including articulated characters.
        std::vector<ContactState> Contacts; ///< Contact manifold points.
    };

    /// Immutable result available to a debugger client independently of the history ring.
    struct CaptureResult
    {
        std::shared_ptr<const SolverCapture> Data;  ///< Present after a complete integration.
        const char* Error = "no capture requested"; ///< Static diagnostic, null when armed or ready.
    };

    /// Optional solver observation with bounded history. No hook is present before Start or after Stop.
    class FOUNDRY_API PhysicsTrace
    {
    public:
        /// @param cpu Owner of the translated step and hook manager.
        explicit PhysicsTrace(bjit::guest::Machine& cpu);
        /// Installs the observation at a verified instruction on the title thread.
        /// @return True when recording, including if already enabled.
        bool Start();
        /// Arms a single full capture on the title thread. Replaces a previous request.
        ///
        /// @param minimumJoints Wait for at least this many links, including sleeping links.
        /// @return Whether both sides of the solver and the integration boundary could be observed.
        bool ArmCapture(std::uint32_t minimumJoints);
        /// @return Stable capture, error or pending state, safe from other threads.
        CaptureResult GetCapture() const;

        /// Removes the observer on the title thread and retains the recorded steps.
        void Stop();
        /// @return Whether the title-thread observation is enabled.
        bool IsRecording() const noexcept;
        /// @param ago Number of preceding steps, zero for the latest.
        /// @return Stable snapshot, empty when outside the retained history. Safe from other threads.
        std::shared_ptr<const PhysicsStep> GetStep(std::size_t ago = 0) const;
        /// @return Number of available snapshots.
        std::size_t GetSize() const;

    private:
        /// @param solver Title solver whose collision generation has just completed.
        void Record(const black::PhysicsSolver& solver);

        /// Publishes one complete capture or a static diagnostic and disarms the request.
        ///
        /// @param error Null for a complete record.
        void PublishCapture(const char* error);

        std::shared_ptr<SolverCapture> recording;             ///< Private to the title thread until publication.
        std::uint32_t requiredJoints = 0;                     ///< Lower bound for the requested update.
        bjit::guest::Address recordingWorld = 0;              ///< Identifies the in-flight update.
        bool solved = false;                                  ///< Whether responses were copied for this update.
        CaptureResult capture;                                ///< Stable result under the history mutex.
        std::optional<hooks::OwnedHookGroup> captureObserver; ///< Extra boundaries only for full capture sessions.
        bjit::guest::Machine& machine;                        ///< Owns the code being observed.
        mutable std::mutex mutex;                             ///< Guards history publication.
        std::array<PhysicsStep, 240> history = {};            ///< Circular history with lazy allocation.
        std::size_t next = 0;                                 ///< Next slot to publish.
        std::size_t used = 0;                                 ///< Number of occupied slots.
        std::uint64_t sequence = 0;                           ///< Number of recorded steps.
        mutable std::shared_ptr<const PhysicsStep> published; ///< Last immutable reading shared with other views.
        PhysicsStep pending = {};                             ///< Reusable writer storage.
        std::optional<hooks::OwnedHookGroup> observer;        ///< Removed before storage is released.
    };
}
