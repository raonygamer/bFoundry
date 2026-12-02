#include "RetailText.hpp"
#include "../catalog/Catalog.hpp"
#include <blackout/Context.hpp>
#include <blackout/GAllocator.hpp>
#include <cstring>

namespace localization
{
    namespace
    {
        // US retail string table lookup takes one string ID on the guest stack.
        struct LookupFrame
        {
            static constexpr std::uint32_t Function = 0x001F3A80;
            std::uint32_t ReturnAddress, StringID;
        };
    }

    RetailText& RetailText::instance()
    {
        static RetailText s_Text;
        return s_Text;
    }

    bool RetailText::start(const blackout::ModAPI& api)
    {
        return blackout::bindGuestMemory(api) && api.registerHook(LookupFrame::Function, lookup, &m_Lookup);
    }

    bool RetailText::bind(std::uint32_t stringID, const char* key)
    {
        if (!Catalog::instance().hasKey(key))
            return false;
        auto [entry, inserted] = m_Rows.try_emplace(stringID);
        if (inserted)
            entry->second.Key = key;
        return inserted;
    }

    bool RetailText::bindLiteral(std::uint32_t stringID, const char* literal)
    {
        if (!literal || !*literal)
            return false;
        auto [entry, inserted] = m_Rows.try_emplace(stringID);
        if (inserted)
            entry->second.Literal = literal;
        return inserted;
    }

    void RetailText::lookup(X86Context* cpu, std::uint8_t* base)
    {
        auto& text = instance();
        const auto id = blackout::GPointer<LookupFrame>(cpu->esp)->StringID;
        text.m_Lookup(cpu, base);
        auto row = text.m_Rows.find(id);
        if (row != text.m_Rows.end() && (cpu->eax || row->second.Literal))
        {
            if (auto result = text.address(row->second))
                cpu->eax = result;
        }
    }

    std::uint32_t RetailText::address(Row& row)
    {
        auto& catalog = Catalog::instance();
        const auto revision = row.Literal ? 1 : catalog.revision();
        if (row.Revision.load(std::memory_order_acquire) == revision)
            return row.Address.load(std::memory_order_relaxed);
        std::lock_guard lock(m_Mutex);
        bool found = row.Literal != nullptr;
        const std::string value = row.Literal ? row.Literal : catalog.text(nullptr, row.Key, {}, found);
        if (!found || value.empty())
            return 0;
        auto& stored = m_Strings[value];
        if (!stored)
        {
            stored = blackout::GAllocator::allocate<char>(value.size() + 1);
            if (!stored)
                return 0;
            std::memcpy(stored.resolve(), value.c_str(), value.size() + 1);
        }
        row.Address.store(stored.address(), std::memory_order_relaxed);
        row.Revision.store(revision, std::memory_order_release);
        return stored.address();
    }

    void RetailText::stop()
    {
        for (const auto& [text, buffer] : m_Strings)
            blackout::GAllocator::free(buffer);
        m_Strings.clear();
        m_Rows.clear();
    }
}
