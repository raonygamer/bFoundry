#include <foundry/debug/FunctionView.hpp>
#include <runner/tests/Suite.hpp>

/// @return Zero when byte ranges, addresses and the displayed architecture agree.
static int Run()
{
    using foundry::debug::FunctionView;
    bjit::guest::TranslationView block = {};
    block.Host = 0x100000000;
#if defined(__aarch64__)
    // Skip the first NOP, branch over an unallocated word, then return.
    block.Code = { 0x1F, 0x20, 0x03, 0xD5, 0x02, 0x00, 0x00, 0x14, 0xFF, 0xFF, 0xFF, 0xFF, 0xC0, 0x03, 0x5F, 0xD6 };
    const auto lines = FunctionView::Disassemble(block, 4, block.Code.size());
    if (FunctionView::HostName != "AArch64" || lines.size() != 3 || lines[0].Address != block.Host + 4 || !lines[0].Text.starts_with("b ") || !lines[0].Text.contains("10000000c") || !lines[1].Text.starts_with(".word") || lines[2].Address != block.Host + 12 || lines[2].Text != "ret")
        return 1;
    if (!FunctionView::Disassemble(block, 4, 7).empty() || !FunctionView::Disassemble(block, 3, 12).empty())
        return 2;
#else
    block.Code = { 0x90, 0x48, 0x89, 0xD8, 0xC3 };
    const auto lines = FunctionView::Disassemble(block, 1, block.Code.size());
    if (FunctionView::HostName != "AMD64" || lines.size() != 2 || lines[0].Address != block.Host + 1 || lines[0].Text != "mov rax, rbx" || lines[1].Address != block.Host + 4 || lines[1].Text != "ret")
        return 1;
#endif
    return !FunctionView::Disassemble(block, 0, block.Code.size() + 1).empty();
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
