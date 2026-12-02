#include "RawCallbackEntries.hpp"
#include "GuestCallbacks.hpp"
#include <Zydis/Zydis.h>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <windows.h>

namespace mods
{
    namespace
    {
        // Win64 raw GuestFunction has two parameters. Bind its guest identity in R8
        // before tail-calling the same three-parameter dispatcher used by the guest.
        constexpr std::size_t s_EntryBytes = 32;
        constexpr std::uint32_t s_EntriesPerPage = 4096 / s_EntryBytes;

        void enterRaw(X86Context* cpu, std::uint8_t* base, std::uint32_t address)
        {
            GuestCallbacks::dispatch(address, *cpu, base);
        }

        struct PageDeleter
        {
            void operator()(std::uint8_t* page) const
            {
                VirtualFree(page, 0, MEM_RELEASE);
            }
        };

        using Page = std::unique_ptr<std::uint8_t, PageDeleter>;

        class EntryWriter
        {
        public:
            explicit EntryWriter(std::uint8_t* entry) :
                m_Cursor(entry)
            {
            }

            bool append(ZydisMnemonic mnemonic, ZydisRegister reg = ZYDIS_REGISTER_NONE, std::uint64_t value = 0)
            {
                ZydisEncoderRequest instruction{};
                instruction.machine_mode = ZYDIS_MACHINE_MODE_LONG_64;
                instruction.mnemonic = mnemonic;
                if (reg != ZYDIS_REGISTER_NONE)
                {
                    instruction.operand_count = 1;
                    instruction.operands[0].type = ZYDIS_OPERAND_TYPE_REGISTER;
                    instruction.operands[0].reg.value = reg;
                }
                if (mnemonic == ZYDIS_MNEMONIC_MOV)
                {
                    instruction.operand_count = 2;
                    instruction.operands[1].type = ZYDIS_OPERAND_TYPE_IMMEDIATE;
                    instruction.operands[1].imm.u = value;
                }
                auto size = m_Remaining;
                if (!ZYAN_SUCCESS(ZydisEncoderEncodeInstruction(&instruction, m_Cursor, &size)))
                    return false;
                m_Cursor += size;
                m_Remaining -= size;
                return true;
            }

        private:
            std::uint8_t* m_Cursor;
            std::size_t m_Remaining = s_EntryBytes;
        };

        Page makePage(std::uint32_t firstAddress)
        {
            constexpr auto bytes = s_EntryBytes * s_EntriesPerPage;
            Page page(static_cast<std::uint8_t*>(VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)));
            if (!page)
                return {};
            for (std::uint32_t i = 0; i < s_EntriesPerPage; ++i)
            {
                EntryWriter entry(page.get() + i * s_EntryBytes);
                if (!entry.append(ZYDIS_MNEMONIC_ENDBR64) || !entry.append(ZYDIS_MNEMONIC_MOV, ZYDIS_REGISTER_R8, firstAddress + i) || !entry.append(ZYDIS_MNEMONIC_MOV, ZYDIS_REGISTER_RAX, reinterpret_cast<std::uintptr_t>(&enterRaw)) || !entry.append(ZYDIS_MNEMONIC_JMP, ZYDIS_REGISTER_RAX))
                    return {};
            }
            DWORD previous{};
            if (!VirtualProtect(page.get(), bytes, PAGE_EXECUTE_READ, &previous) || !FlushInstructionCache(GetCurrentProcess(), page.get(), bytes))
                return {};
            return page;
        }

        std::mutex s_PageMutex;
        std::unordered_map<std::uint32_t, Page> s_Pages;
    }

    blackout::GuestFunction RawCallbackEntries::resolve(std::uint32_t address) noexcept
    {
        if (!GuestCallbacks::issued(address))
            return nullptr;
        const auto offset = address % s_EntriesPerPage;
        const auto firstAddress = address - offset;
        try
        {
            std::lock_guard lock(s_PageMutex);
            auto it = s_Pages.find(firstAddress);
            if (it == s_Pages.end())
            {
                auto page = makePage(firstAddress);
                if (!page)
                    return nullptr;
                it = s_Pages.emplace(firstAddress, std::move(page)).first;
            }
            return reinterpret_cast<blackout::GuestFunction>(it->second.get() + offset * s_EntryBytes);
        }
        catch (...)
        {
            return nullptr;
        }
    }
}
