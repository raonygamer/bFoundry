#include <foundry/debug/FunctionView.hpp>

#include <Zydis/Zydis.h>

#include <format>

namespace foundry::debug
{
    std::vector<HostLine> FunctionView::Disassemble(const bjit::guest::TranslationView& block, std::size_t first, std::size_t end)
    {
        std::vector<HostLine> result;
        while (first < end && end <= block.Code.size())
        {
            ZydisDisassembledInstruction instruction;
            const auto address = block.Host + first;
            if (!ZYAN_SUCCESS(ZydisDisassembleIntel(ZYDIS_MACHINE_MODE_LONG_64, address, block.Code.data() + first, end - first, &instruction)))
            {
                result.push_back({ address, std::format("db {:02X}", block.Code[first++]) });
                continue;
            }
            result.push_back({ address, instruction.text });
            first += instruction.info.length;
        }
        return result;
    }
}
