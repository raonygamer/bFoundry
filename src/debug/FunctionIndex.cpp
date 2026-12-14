#include <foundry/debug/FunctionIndex.hpp>

#include <foundry/GSymbolTable.hpp>
#include <libhat/scanner.hpp>
#include <libhat/signature.hpp>

#include <algorithm>
#include <charconv>
#include <cstring>
#include <format>

namespace foundry::debug
{
    namespace
    {
        constexpr std::size_t MaxHits = 4096; ///< Maximum raw signature matches per query.

        /// @param character ASCII query character.
        /// @return Its lowercase spelling.
        char Lower(char character)
        {
            return character >= 'A' && character <= 'Z' ? static_cast<char>(character + ('a' - 'A')) : character;
        }

        /// @param value Substring candidate.
        /// @param query User filter.
        /// @return Whether the query occurs, ignoring ASCII case.
        bool Contains(std::string_view value, std::string_view query)
        {
            return std::ranges::contains_subrange(value, query, {}, Lower, Lower);
        }
    }

    FunctionIndex::FunctionIndex(bjit::guest::Machine& cpu, const GSymbolTable& symbols) :
        machine(cpu)
    {
        const auto* image = machine.GetExecutable();
        if (!image)
        {
            return;
        }
        for (std::size_t i = 0; i < image->GetSections().size(); ++i)
        {
            const auto& section = image->GetSections()[i];
            if (section.Has(bjit::xbe::SectionFlags::Executable) && machine.IsSectionLoaded(i))
            {
                Section code = { section.VirtualAddress, std::vector<std::byte>(section.VirtualSize) };
                if (machine.ReadMemory(code.Start, code.Bytes))
                {
                    sections.push_back(std::move(code));
                }
            }
        }
        for (auto& [address, name] : symbols.Functions())
        {
            if (!Code(address).empty())
            {
                functions.emplace(address, Definition{ std::move(name), "symbol" });
            }
        }
        if (!Code(image->GetEntryPoint()).empty())
        {
            functions.try_emplace(image->GetEntryPoint(), "XBE entry", "entry");
        }
        for (const auto& hook : machine.GetHookManager().GetHooks())
        {
            if (!hook.Instruction && !Code(hook.Address).empty())
            {
                functions.try_emplace(hook.Address, "", "hook");
            }
        }
        // A stripped XBE has no complete function table. E8 rel32 targets in executable
        // sections are candidates only. Embedded data can also contain that byte.
        for (const auto& section : sections)
        {
            constexpr std::size_t CallSize = 1 + sizeof(std::uint32_t);
            for (std::size_t offset = 0; offset + CallSize <= section.Bytes.size(); ++offset)
            {
                if (section.Bytes[offset] != std::byte{ 0xE8 })
                {
                    continue;
                }
                std::uint32_t displacement;
                std::memcpy(&displacement, section.Bytes.data() + offset + 1, sizeof(displacement));
                const auto destination = static_cast<Address>(section.Start + offset + CallSize + displacement);
                if (!Code(destination).empty())
                {
                    functions.try_emplace(destination, "", "call");
                }
            }
        }
    }

    std::span<const std::byte> FunctionIndex::Code(Address at) const
    {
        for (const auto& section : sections)
        {
            if (at >= section.Start && at - section.Start < section.Bytes.size())
            {
                return std::span(section.Bytes).subspan(at - section.Start);
            }
        }
        return {};
    }

    bool FunctionIndex::IsEntry(Address at) const
    {
        return functions.contains(at);
    }

    std::string_view FunctionIndex::Name(Address at) const
    {
        const auto match = functions.find(at);
        return match == functions.end() ? std::string_view{} : std::string_view(match->second.Name);
    }

    FunctionEntry FunctionIndex::Describe(Address at, std::string_view source) const
    {
        const auto name = Name(at);
        return { at, name.empty() ? std::format("sub_{:08X}", at) : std::string(name), source, machine.GetTranslationAt(at).has_value() };
    }

    std::vector<FunctionEntry> FunctionIndex::Search(std::string_view query, std::string& error) const
    {
        error.clear();
        std::vector<FunctionEntry> matches;
        if (query.size() > 192)
        {
            error = "Query exceeds 192 characters.";
            return matches;
        }
        if (query.size() >= 4 && Contains(query.substr(0, 4), "sig "))
        {
            const auto pattern = hat::parse_signature(query.substr(4));
            if (!pattern.has_value() || pattern.value().empty() || std::ranges::none_of(pattern.value(), [](auto byte)
            {
                return byte.mask() != std::byte{};
            }))
            {
                error = "Use sig followed by hex bytes and ? wildcards.";
                return matches;
            }
            for (const auto& section : sections)
            {
                const auto* cursor = section.Bytes.data();
                const auto* end = cursor + section.Bytes.size();
                while (static_cast<std::size_t>(end - cursor) >= pattern.value().size())
                {
                    const auto hit = hat::find_pattern(cursor, end, pattern.value());
                    if (!hit.has_result())
                    {
                        break;
                    }
                    if (matches.size() == MaxHits)
                    {
                        error = "Showing the first 4096 hits. Refine the pattern.";
                        return matches;
                    }
                    matches.push_back(Describe(section.Start + static_cast<Address>(hit.get() - section.Bytes.data()), "bytes"));
                    cursor = hit.get() + 1;
                }
            }
            return matches;
        }
        const bool explicitAddress = query.starts_with("0x") || query.starts_with("0X");
        if (explicitAddress)
        {
            query.remove_prefix(2);
        }
        Address address = 0;
        const auto parsed = query.empty() ? std::from_chars_result{} : std::from_chars(query.data(), query.data() + query.size(), address, 16);
        const bool hex = !query.empty() && parsed.ec == std::errc{} && parsed.ptr == query.data() + query.size();
        if (hex && !Code(address).empty())
        {
            const auto entry = functions.find(address);
            matches.push_back(Describe(address, entry == functions.end() ? "address" : entry->second.Source));
            return matches;
        }
        if (explicitAddress)
        {
            error = "Enter a loaded executable address.";
            return matches;
        }
        for (const auto& [entry, definition] : functions)
        {
            if (!query.empty() && !Contains(definition.Name, query) && !((hex || (query.size() >= 4 && Contains(query.substr(0, 4), "sub_"))) && Contains(std::format("sub_{:08X}", entry), query)))
            {
                continue;
            }
            matches.push_back(Describe(entry, definition.Source));
        }
        return matches;
    }
}
