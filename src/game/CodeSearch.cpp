#include <foundry/game/CodeSearch.hpp>

#include <foundry/Logger.hpp>

#include <bjit/guest/Machine.hpp>

#include <libhat/scanner.hpp>
#include <libhat/signature.hpp>

#include <cstddef>

namespace foundry::game
{
    std::optional<bjit::guest::Address> CodeSearch::find(std::string_view section, std::string_view signature, std::int32_t offset) const
    {
        const auto parsed = hat::parse_signature(signature);
        if (!parsed.has_value())
        {
            Logger::error("game: signature {} invalid", signature);
            return std::nullopt;
        }
        const bjit::xbe::File* image = m_Recompiler.GetExecutable();
        if (!image)
        {
            return std::nullopt;
        }
        for (std::size_t index = 0; index < image->GetSections().size(); index++)
        {
            const bjit::xbe::Section& candidate = image->GetSections()[index];
            if (candidate.Name != section || !m_Recompiler.IsSectionLoaded(index))
            {
                continue;
            }
            const auto* begin = bjit::guest::ToPointer<const std::byte>(candidate.VirtualAddress);
            const auto* end = begin + candidate.VirtualSize;
            const auto first = hat::find_pattern(begin, end, parsed.value());
            if (!first.has_result())
            {
                break;
            }
            if (hat::find_pattern(first.get() + 1, end, parsed.value()).has_result())
            {
                Logger::warn("game: signature {} ambiguous in {}", signature, section);
                return std::nullopt;
            }
            return static_cast<bjit::guest::Address>(bjit::guest::ToAddress(first.get()) + offset);
        }
        Logger::warn("game: signature {} not found in {}", signature, section);
        return std::nullopt;
    }

    bool CodeSearch::matches(bjit::guest::Address address, std::string_view signature) const
    {
        const auto parsed = hat::parse_signature(signature);
        if (!parsed.has_value())
        {
            Logger::error("game: signature {} invalid", signature);
            return false;
        }
        const bjit::xbe::File* image = m_Recompiler.GetExecutable();
        if (!image)
        {
            return false;
        }
        const std::uint64_t end = std::uint64_t{ address } + parsed.value().size();
        for (std::size_t index = 0; index < image->GetSections().size(); index++)
        {
            const bjit::xbe::Section& section = image->GetSections()[index];
            if (address < section.VirtualAddress || end > std::uint64_t{ section.VirtualAddress } + section.VirtualSize || !m_Recompiler.IsSectionLoaded(index))
            {
                continue;
            }
            const auto* code = bjit::guest::ToPointer<const std::byte>(address);
            for (std::size_t i = 0; i < parsed.value().size(); i++)
            {
                const hat::signature_element& element = parsed.value()[i];
                if ((code[i] & element.mask()) != element.value())
                {
                    return false;
                }
            }
            return true;
        }
        return false;
    }
}
