#pragma once

#include <foundry/Version.hpp>

#include <cstdint>
#include <type_traits>

namespace foundry
{
    /// Look up active names or resolve a package's own descriptions. Cache addresses after startup.
    struct Symbols
    {
        static constexpr const char* Name = "foundry:symbols";            ///< Registry and release mapping.
        static constexpr foundry::Version Version = { 1, 0, 0 };          ///< Initial contract.
        void* Owner;                                                      ///< Running title.
        std::uint32_t (*Lookup)(void*, const char*) noexcept;             ///< Exact registered name or zero.
        std::uint32_t (*Map)(void*, std::uint32_t, const char*) noexcept; ///< Map a USA address, then verify nonempty code.

        /// @param name Exact, null-terminated spelling.
        /// @return Runtime address, zero if the symbol is absent.
        std::uint32_t Find(const char* name) const noexcept
        {
            return Lookup(Owner, name);
        }

        /// @param address USA address.
        /// @param code Byte pattern with ? wildcards. Empty for data.
        /// @return Mapped location or zero for a mismatch. Does not modify the registry.
        std::uint32_t Resolve(std::uint32_t address, const char* code = "") const noexcept
        {
            return Map(Owner, address, code);
        }

        /// @param symbol Local description carrying Address and Code fields.
        /// @return Address in this release, zero if the signature differs.
        template <class T>
            requires requires(const T& value) { value.Address; value.Code; }
        std::uint32_t Resolve(const T& symbol) const noexcept
        {
            return Resolve(symbol.Address, symbol.Code);
        }
    };

    /// Checked reads of mapped title memory.
    struct Memory
    {
        static constexpr const char* Name = "foundry:memory";                       ///< Guest address space.
        static constexpr foundry::Version Version = { 1, 0, 0 };                    ///< Initial contract.
        void* Owner;                                                                ///< Running title.
        std::uint32_t (*Copy)(void*, std::uint32_t, void*, std::uint32_t) noexcept; ///< Copy count bytes to caller storage.

        /// @param address Mapped title address.
        /// @param value Destination with the title's layout.
        /// @return True on a complete read.
        template <class T>
        bool Read(std::uint32_t address, T& value) const noexcept
        {
            static_assert(std::is_trivially_copyable_v<T> && !std::is_pointer_v<T> && sizeof(T) <= UINT32_MAX);
            return Copy(Owner, address, &value, sizeof(T)) != 0;
        }
    };

    /// Borrowed registers valid for one instruction callback on the executing title thread.
    struct Instruction
    {
        std::uint32_t Address; ///< Hooked instruction.
        std::uint32_t Thread;  ///< Title thread ID.
        std::uint32_t* EAX;    ///< Accumulator.
        std::uint32_t* ECX;    ///< Counter.
        std::uint32_t* EDX;    ///< Data.
        std::uint32_t* EBX;    ///< Base.
        std::uint32_t* ESP;    ///< Stack pointer.
        std::uint32_t* EBP;    ///< Frame pointer.
        std::uint32_t* ESI;    ///< Source index.
        std::uint32_t* EDI;    ///< Destination index.
        std::uint32_t* Flags;  ///< Processor flags.
    };

    /// Instruction registrations owned and drained by the loader.
    struct Hooks
    {
        static constexpr const char* Name = "foundry:hooks";                  ///< Title instruction hooks.
        static constexpr foundry::Version Version = { 1, 0, 0 };              ///< Initial contract.
        using Callback = void (*)(void*, const Instruction*) noexcept;        ///< May run on multiple title threads.
        void* Owner;                                                          ///< Registration group.
        std::uint32_t (*Add)(void*, std::uint32_t, void*, Callback) noexcept; ///< Install during OnLoad.

        /// @param address Verified instruction in the running release.
        /// @param handler Callable kept alive until unload.
        /// @return Whether registration succeeded.
        template <class T>
        bool Before(std::uint32_t address, T& handler) const noexcept
        {
            static_assert(std::is_nothrow_invocable_v<T&, const Instruction&>);
            return Add(Owner, address, &handler, Invoke<T>) != 0;
        }

    private:
        /// @param object Borrowed handler in the registering library.
        /// @param state Register references for the current instruction.
        template <class T>
        static void Invoke(void* object, const Instruction* state) noexcept
        {
            (*static_cast<T*>(object))(*state);
        }
    };
}
