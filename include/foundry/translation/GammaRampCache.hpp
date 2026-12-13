#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Display.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>

#include <array>
#include <cstdint>
#include <mutex>
#include <optional>

namespace foundry::translation
{
    /// Reuses the title's own gamma table while its inputs and all three output channels remain intact.
    ///
    /// @note At 0x176360 the title raises each index times 1/255 to a fixed power, then applies the
    ///       display controls. Only ESI and the x87 control word supply variable inputs. The ten
    ///       callers of 0x1762B0 do not consume the x87 comparison flags left by the CRT. In particular
    ///       the zero index takes a special path comparing the exponent at 0xA376D.
    class FOUNDRY_API GammaRampCache
    {
    public:
        /// Installs both loop hooks only for a recognized display routine.
        ///
        /// @param machine Machine running the title.
        explicit GammaRampCache(bjit::guest::Machine& machine);

    private:
        /// Inputs of a single invocation. The fourth colour lane never reaches the x87.
        struct Inputs
        {
            bjit::guest::ThreadID Thread;           ///< Title thread that entered the loop.
            GPointer<const black::Display> Display; ///< Display object passed in ESI.
            std::uint16_t Control;                  ///< Guest x87 masks, precision and rounding.
            std::array<std::uint32_t, 5> Values;    ///< Exact bits of the RGB gains, fade and brightness.

            /// @param other Invocation to compare.
            /// @return Whether the title would repeat the same calculation.
            bool operator==(const Inputs& other) const noexcept = default;
        };

        /// Reads the variables used by the title without doing floating-point work on the host.
        ///
        /// @param context Guest state before or after the loop.
        /// @return The input key, or no key for unusual operands or unmasked exceptions.
        static std::optional<Inputs> Read(bjit::hook::InstructionContext& context) noexcept;

        /// Starts at the last iteration when the previous ramp is still valid.
        ///
        /// @note The index store at 0x17634E executes once. The loop takes the same index from
        ///       EDI for its stores and from the stack for FILD, then exits at 256.
        ///
        /// @param context Guest state after EDI is cleared.
        void Begin(bjit::hook::InstructionContext& context);

        /// Records a completed ramp before the title compares it with the device's active table.
        ///
        /// @param context Guest state after the final loop branch.
        void Finish(bjit::hook::InstructionContext& context);

        std::mutex mutex;                ///< Protects the snapshots without holding a lock while title code runs.
        std::optional<Inputs> pending;   ///< Full rebuild awaiting the loop exit.
        std::optional<Inputs> completed; ///< Key for the last uninterrupted rebuild.
        black::GammaRamp output;         ///< Bytes the title produced for the completed key.
        hooks::OwnedHookGroup hooks;     ///< Removed before releasing the snapshots.
    };
}
