#include <foundry/ui/debug/InstructionPanel.hpp>

#include <algorithm>
#include <bit>
#include <format>
#include <span>

namespace foundry::ui::debug
{
    using namespace scene;
    using bjit::guest::Address;

    namespace
    {
        constexpr std::size_t WatchCount = 6; ///< Pinned addresses visible below the stack.
        constexpr std::size_t BlockRows = 12; ///< Rows between the header and block tools.

        /// @param machine Owner of the guest mappings.
        /// @param address First byte of a possibly unaligned word.
        /// @return The current word, or no value if any byte has become unavailable.
        std::optional<std::uint32_t> ReadWord(const bjit::guest::Machine& machine, Address address)
        {
            std::uint32_t word;
            if (machine.ReadMemory(address, std::as_writable_bytes(std::span(&word, 1))))
            {
                return word;
            }
            return std::nullopt;
        }

        /// @param address Guest word location.
        /// @param value Last reading.
        /// @return Both hexadecimal and single-precision interpretations.
        std::string Describe(Address address, std::optional<std::uint32_t> value)
        {
            if (!value)
            {
                return std::format("{:08X}   unavailable", address);
            }
            return std::format("{:08X}   {:08X}   {:>12.5g}", address, *value, std::bit_cast<float>(*value));
        }
    }

    void InstructionPanel::Pin(Address address)
    {
        if (std::ranges::find(watches, address, &Watch::Address) != watches.end())
        {
            message = "Already watching this address.";
        }
        else if (watches.size() == WatchCount)
        {
            message = "Click a watched word to free a slot.";
        }
        else
        {
            watches.push_back({ address, ReadWord(machine, address), {} });
            message = "Watching four bytes. Click a watch to remove it.";
        }
    }

    void InstructionPanel::Memory(Painter& painter)
    {
        painter.Text("STACK   /   HEX            FLOAT", { 852.f, 164.f }, 18.f, White);
        if (snapshot)
        {
            const Address esp = snapshot->Registers.ESP;
            for (std::uint32_t index = 0; index < 7; ++index)
            {
                const Address address = esp + index * sizeof(std::uint32_t);
                if (address < esp)
                {
                    break;
                }
                const auto value = ReadWord(machine, address);
                Control(painter, { 851.f, 190.f + static_cast<float>(index) * Row, 380.f, Row }, Describe(address, value), [this, address]
                {
                    Pin(address);
                });
            }
        }
        else
        {
            painter.Text("Pause to inspect ESP", { 852, 191 }, 18.f, Faint);
        }
        painter.Text("LIVE WATCHES", { 852.f, 408.f }, 19.f, White);
        const bool typing = editing && enteringWatch;
        Control(painter, { 1052, 404, 175, Row }, typing ? "0x" + *editing + "_" : "+ ADDRESS", [this]
        {
            enteringWatch = true;
            editing.emplace();
        }, typing);

        const auto now = std::chrono::steady_clock::now();
        float y = 439.f;
        for (auto& watch : watches)
        {
            const auto address = watch.Address;
            const auto word = ReadWord(machine, address);
            if (word != watch.Value)
            {
                watch.Changed = now;
                watch.Value = word;
            }
            if (now - watch.Changed < std::chrono::seconds(1))
            {
                painter.Rectangle({ 840, y + 9.f, 6, 10 }, Amber);
            }
            Control(painter, { 851, y, 380, Row }, Describe(address, word), [this, address]
            {
                std::erase_if(watches, [address](const Watch& item)
                {
                    return item.Address == address;
                });
                message.clear();
            });
            y += Row;
        }
        painter.Text("Click stack words to pin. Values are live.", { 851, 627 }, 16.f, Faint);
    }

    void InstructionPanel::CaptureBlocks(Address address)
    {
        blocks = machine.GetTranslations();
        auto entry = std::ranges::lower_bound(blocks, address, {}, &bjit::guest::Translation::Entry);
        if (snapshot && !location && address == snapshot->Registers.EIP)
        {
            const auto current = std::ranges::find_if(blocks, [resume = snapshot->HostResume](const bjit::guest::Translation& block)
            {
                const auto start = reinterpret_cast<std::uintptr_t>(block.Code);
                return resume >= start && resume - start < block.Size;
            });
            if (current != blocks.end())
            {
                entry = current;
                address = current->Entry;
            }
        }
        selectedBlock.reset();
        if (entry != blocks.end() && entry->Entry == address)
        {
            selectedBlock = static_cast<std::size_t>(entry - blocks.begin());
        }
        const auto limit = blocks.size() - std::min(blocks.size(), BlockRows);
        firstBlock = std::min(limit, static_cast<std::size_t>(entry - blocks.begin()));
    }

    void InstructionPanel::ScrollBlocks(float direction)
    {
        if (direction > 0 && firstBlock)
        {
            firstBlock -= std::min(firstBlock, BlockRows);
        }
        else if (direction < 0 && firstBlock + BlockRows < blocks.size())
        {
            firstBlock = std::min(firstBlock + BlockRows, blocks.size() - BlockRows);
        }
    }

    void InstructionPanel::Blocks(Painter& painter)
    {
        painter.Text("ENTRY       INSNS    HOST BYTES", { 852.f, 164.f }, 18.f, White);
        float y = 191.f;
        for (auto index = firstBlock; index < std::min(firstBlock + BlockRows, blocks.size()); ++index)
        {
            const auto& block = blocks[index];
            const auto label = std::format("{:08X}   {:>6}    {:>8}  {}", block.Entry, block.Instructions, block.Size, block.Bypass ? "ORIG" : "");
            Control(painter, { 851, y, 377, Row }, label, [this, index]
            {
                selectedBlock = index;
                trail.clear();
                location = blocks[index].Entry;
                editing.reset();
                message = "Invalidating retires translations covering the entry. Running code can finish.";
            }, selectedBlock == index);
            y += Row;
        }
        Control(painter, { 851, 545, 42, Row }, "<", [this]
        {
            ScrollBlocks(1);
        });
        Control(painter, { 901, 545, 42, Row }, ">", [this]
        {
            ScrollBlocks(-1);
        });
        painter.Text(std::format("{} - {} OF {}", blocks.empty() ? 0 : firstBlock + 1, std::min(firstBlock + BlockRows, blocks.size()), blocks.size()), { 1226, 549 }, 18.f, Ink, TextAlign::Right);
        Control(painter, { 851, 585, 130, Row }, "REFRESH", [this]
        {
            const Address start = blocks.empty() ? 0 : blocks[firstBlock].Entry;
            CaptureBlocks(selectedBlock ? blocks[*selectedBlock].Entry : start);
        });
        std::function<void()> invalidate;
        if (selectedBlock)
        {
            invalidate = [this, address = blocks[*selectedBlock].Entry]
            {
                machine.Retranslate(address, 1);
                CaptureBlocks(address);
                message = std::format("Retired translations at {:08X}. Dispatch can translate the code again.", address);
            };
        }
        Control(painter, { 988, 585, 240, Row }, "INVALIDATE ENTRY", std::move(invalidate));
        if (selectedBlock)
        {
            painter.Text(std::format("SELECTED  {:08X}", blocks[*selectedBlock].Entry), { 852, 626 }, 17.f, Amber);
        }
    }
}
