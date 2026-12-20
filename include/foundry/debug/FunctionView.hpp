#pragma once

#include <foundry/debug/FunctionIndex.hpp>

namespace foundry::debug
{
    /// One step actually taken by the translator or a current hook registration.
    struct CodeAnnotation
    {
        std::string_view Stage; ///< Stable display key.
        std::string Text;       ///< Replacement or explanation.
    };

    /// One host instruction in the selected emission range.
    struct HostLine
    {
        std::uintptr_t Address; ///< Current host instruction address.
        std::string Text;       ///< Native mnemonic and operands.
    };

    /// One line of an instruction-aligned comparison.
    struct InstructionDelta
    {
        std::string_view Stage; ///< Owner of the edit or the host ISA for unchanged lowering.
        char Sign;              ///< Minus for a removed instruction, plus for an insertion, space for context.
        std::uintptr_t Host;    ///< Active host address, zero for guest and reference lines.
        std::string Text;       ///< Disassembled instruction.
    };

    /// Transient comparison for one selected translation.
    struct BlockDiff
    {
        std::map<bjit::guest::Address, std::vector<InstructionDelta>> Rows; ///< Edits by owning guest instruction.
        std::string Error;                                                  ///< Stale or unavailable translation.
    };

    /// A guest instruction and its link into a cached translation.
    struct GuestLine
    {
        bjit::guest::Address Address = 0;  ///< Guest instruction pointer.
        std::string Text;                  ///< Original i386 Intel syntax.
        std::string Bytes;                 ///< Hexadecimal input for signature search.
        bjit::guest::Address Target = 0;   ///< Followable direct call or jump.
        bjit::guest::Address Block = 0;    ///< Active translation entry, zero when absent.
        bjit::guest::Address Owner = 0;    ///< Guest instruction owning the emitted code, including multi-instruction rules.
        std::uintptr_t HostStart = 0;      ///< Identifies this particular emission across invalidation.
        std::vector<CodeAnnotation> Notes; ///< All applicable layers.
        std::vector<HostLine> Host;        ///< Disassembly for this owner only.
        bool Bypass = false;               ///< Original code behind a host binding.
        bool Debug = false;                ///< Probes were active at translation.
        bool T1 = false;                   ///< T1 was enabled.
        bool T2 = false;                   ///< T2 was enabled.
    };

    /// A bounded control-flow walk from one guest entry. Calls are links, never followed implicitly.
    class FOUNDRY_API FunctionView
    {
    public:
        /// Explicit work requested when taking the snapshot.
        enum class Action
        {
            Inspect,    ///< Do not modify the cache.
            Emit,       ///< Translate missing reachable blocks without executing them.
            Invalidate, ///< Retire active entries in the walk.
        };

        /// @param machine Guest whose code cache to inspect.
        /// @param index Current loaded image snapshot.
        /// @param entry Start of the selected function.
        /// @param action Cache operation, performed only for explicit requests.
        /// @param original Prefer a cached CallOriginal translation.
        FunctionView(bjit::guest::Machine& machine, const FunctionIndex& index, bjit::guest::Address entry, Action action, bool original);

        /// Compares one active block against plain lowering and the original guest instructions.
        ///
        /// @param machine Machine owning the cache.
        /// @param row Guest row in this view.
        /// @return Edits owned by the caller, empty for cold or unmodified code.
        BlockDiff Compare(const bjit::guest::Machine& machine, const GuestLine& row) const;

        std::vector<GuestLine> Lines; ///< Rows in ascending guest address order.
        std::string Error;            ///< Failure diagnostic, empty on success.
        std::size_t Changed = 0;      ///< Entries emitted or retired.
        bool Limited = false;         ///< The walk reached its inspection budget.
        bool Indirect = false;        ///< An indirect jump has no statically known destination.

#if defined(__aarch64__)
        static constexpr std::string_view HostName = "AArch64"; ///< Architecture displayed for translated instructions.
#else
        static constexpr std::string_view HostName = "AMD64"; ///< Architecture displayed for translated instructions.
#endif

        /// @param block Translation whose bytes to decode.
        /// @param first First byte offset.
        /// @param end Exclusive end offset.
        /// @return Corresponding host instructions at their original addresses.
        static std::vector<HostLine> Disassemble(const bjit::guest::TranslationView& block, std::size_t first, std::size_t end);

    private:
        /// Adds direct branch destinations to a work list and decodes fallthrough paths.
        /// @param index Loaded code and known entries.
        /// @param entry Selected start.
        void Walk(const FunctionIndex& index, bjit::guest::Address entry);

        /// Maps a cached block onto visible guest instructions.
        /// @param block Owned copy of the cached translation.
        /// @param entry Dispatch entry.
        /// @param bypass Whether this copy bypasses a function hook.
        void Link(const bjit::guest::TranslationView& block, bjit::guest::Address entry, bool bypass);
    };
}
