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

    blackout::GPointer<char> RetailText::bindBuffer(std::uint32_t id, const char* name, std::size_t capacity)
    {
        std::lock_guard lock(m_Mutex);
        if (!name || !capacity || m_Rows.contains(id))
            return {};
        auto& bucket = m_Buckets[id % m_Buckets.size()];
        for (auto* buffer = bucket.load(std::memory_order_relaxed); buffer; buffer = buffer->Next)
            if (buffer->ID == id)
                return buffer->Name == name && buffer->Capacity == capacity ? buffer->Text : blackout::GPointer<char>{};
        auto text = blackout::GAllocator::allocate<char>(capacity);
        if (text)
        {
            *text = 0;
            const auto& entry = m_Buffers.emplace_front(id, name, capacity, text, bucket.load(std::memory_order_relaxed));
            bucket.store(&entry, std::memory_order_release);
        }
        return text;
    }

    bool RetailText::bindSubstitution(std::span<const std::uint32_t> ids, Substitution substitution)
    {
        if (!substitution.Format)
            return false;
        for (auto id : ids)
        {
            auto [entry, inserted] = m_Rows.try_emplace(id);
            if (!inserted)
                return false;
            entry->second.Expansion.emplace(BoundSubstitution{ substitution });
        }
        return true;
    }

    std::uint32_t RetailText::substitute(std::uint32_t id, BoundSubstitution& row, blackout::GPointer<const char> original)
    {
        const auto argument = row.Rule.Argument ? row.Rule.Argument(id) : std::string_view{};
        if (row.Rule.Argument && argument.empty())
            return 0;
        const std::string_view source(original.resolve());
        std::lock_guard lock(m_Mutex);
        const auto revision = Catalog::instance().revision();
        if (row.Source == source && row.Argument == argument && row.Revision == revision)
            return row.Address;
        const auto formatted = row.Rule.Format(source, argument);
        const auto replacement = formatted == source ? 0 : store(formatted);
        if (formatted != source && !replacement)
            return 0;
        row.Revision = revision;
        row.Source = source;
        row.Argument = argument;
        row.Address = replacement;
        return replacement;
    }

    void RetailText::lookup(X86Context* cpu, std::uint8_t* base)
    {
        auto& text = instance();
        const auto id = blackout::GPointer<LookupFrame>(cpu->esp)->StringID;
        text.m_Lookup(cpu, base);
        for (auto* buffer = text.m_Buckets[id % text.m_Buckets.size()].load(std::memory_order_acquire); buffer; buffer = buffer->Next)
            if (buffer->ID == id)
            {
                cpu->eax = buffer->Text.address();
                return;
            }
        auto entry = text.m_Rows.find(id);
        if (entry == text.m_Rows.end() || (!cpu->eax && !entry->second.Literal))
            return;
        auto& row = entry->second;
        const auto replacement = row.Expansion ? text.substitute(id, *row.Expansion, blackout::GPointer<const char>(cpu->eax)) : text.address(row);
        if (replacement)
            cpu->eax = replacement;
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
        const auto stored = store(value);
        if (stored)
        {
            row.Address.store(stored, std::memory_order_relaxed);
            row.Revision.store(revision, std::memory_order_release);
        }
        return stored;
    }

    std::uint32_t RetailText::store(const std::string& value)
    {
        auto& stored = m_Strings[value];
        if (!stored)
        {
            stored = blackout::GAllocator::allocate<char>(value.size() + 1);
            if (!stored)
                return 0;
            std::memcpy(stored.resolve(), value.c_str(), value.size() + 1);
        }
        return stored.address();
    }

    void RetailText::stop()
    {
        for (const auto& [text, buffer] : m_Strings)
            blackout::GAllocator::free(buffer);
        m_Strings.clear();
        m_Rows.clear();
        for (auto& bucket : m_Buckets)
            bucket.store(nullptr, std::memory_order_release);
        for (const auto& buffer : m_Buffers)
            blackout::GAllocator::free(buffer.Text);
        m_Buffers.clear();
    }
}
