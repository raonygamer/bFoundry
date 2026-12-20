#include <foundry/debug/FunctionView.hpp>

#include <capstone/capstone.h>

#include <cstring>
#include <format>

namespace foundry::debug
{
    namespace
    {
        /// One reusable instruction per inspecting thread for cached and baseline blocks.
        struct Decoder
        {
            csh Handle = 0;                 ///< Capstone engine, zero on failure.
            cs_insn* Instruction = nullptr; ///< Storage for the next instruction.

            /// Opens only the little-endian A64 decoder.
            Decoder()
            {
                if (cs_open(CS_ARCH_ARM64, CS_MODE_LITTLE_ENDIAN, &Handle) == CS_ERR_OK)
                {
                    Instruction = cs_malloc(Handle);
                }
            }

            /// Drops the reusable instruction before the engine.
            ~Decoder()
            {
                if (Instruction)
                {
                    cs_free(Instruction, 1);
                }
                if (Handle)
                {
                    cs_close(&Handle);
                }
            }

            Decoder(const Decoder&) = delete;
            Decoder& operator=(const Decoder&) = delete;
        };
    }

    std::vector<HostLine> FunctionView::Disassemble(const bjit::guest::TranslationView& block, std::size_t first, std::size_t end)
    {
        std::vector<HostLine> result;
        if (first >= end || end > block.Code.size() || first % 4 != 0)
        {
            return result;
        }
        thread_local Decoder decoder;
        result.reserve((end - first) / 4);
        for (; end - first >= 4; first += 4)
        {
            const auto address = block.Host + first;
            const auto* bytes = block.Code.data() + first;
            std::uint64_t pc = address;
            std::size_t length = 4;
            auto* instruction = decoder.Instruction;
            if (instruction && cs_disasm_iter(decoder.Handle, &bytes, &length, &pc, instruction))
            {
                std::string text = instruction->mnemonic;
                if (instruction->op_str[0])
                {
                    text += ' ';
                    text += instruction->op_str;
                }
                result.push_back({ address, std::move(text) });
            }
            else
            {
                std::uint32_t word;
                std::memcpy(&word, block.Code.data() + first, sizeof(word));
                result.push_back({ address, std::format(".word 0x{:08X}", word) });
            }
        }
        return result;
    }
}
