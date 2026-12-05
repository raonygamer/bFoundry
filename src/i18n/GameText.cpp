#include <blackout/i18n/GameText.hpp>

#include <blackout/i18n/Catalog.hpp>

#include <blackout/GAllocator.hpp>
#include <blackout/HookGroup.hpp>
#include <blackout/Logger.hpp>

#include <cstring>

namespace blackout::i18n
{
    namespace
    {
        // The table's lookup, thiscall: the string with an ID, or null.
        using Lookup = GPointer<const char>(std::uint32_t);
    }

    GameText::~GameText()
    {
        for (const auto& [text, stored] : m_Strings)
        {
            GAllocator::free(stored);
        }
        for (const Buffer& buffer : m_Buffers)
        {
            GAllocator::free(buffer.Text);
        }
    }

    bool GameText::hook(HookGroup& hooks, const GSymbolTable& symbols)
    {
        const GFunction<Lookup> lookup = symbols.function<Lookup>("StringTable::lookup");
        m_Hooked = hooks.hookFunction(lookup, [this](GOriginal<Lookup>& original, std::uint32_t id)
        {
            return this->lookup(id, original(id));
        }, bjit::CallingConvention::Stdcall);
        if (!m_Hooked)
        {
            Logger::warn("the game's strings cannot be replaced: StringTable::lookup is not named");
        }
        return m_Hooked;
    }

    bool GameText::bind(std::uint32_t id, std::string key)
    {
        if (key.empty())
        {
            return false;
        }
        const auto [row, inserted] = m_Rows.try_emplace(id);
        if (inserted)
        {
            row->second.Key = std::move(key);
        }
        return inserted;
    }

    bool GameText::bindLiteral(std::uint32_t id, std::string text)
    {
        if (text.empty())
        {
            return false;
        }
        const auto [row, inserted] = m_Rows.try_emplace(id);
        if (inserted)
        {
            row->second.Literal = std::move(text);
        }
        return inserted;
    }

    bool GameText::bindSubstitution(std::span<const std::uint32_t> ids, Substitution substitution)
    {
        if (!substitution.Format)
        {
            return false;
        }
        for (const std::uint32_t id : ids)
        {
            const auto [row, inserted] = m_Rows.try_emplace(id);
            if (!inserted)
            {
                return false;
            }
            row->second.Expansion.emplace(BoundSubstitution{ substitution, {}, {}, nullptr, 0 });
        }
        return true;
    }

    GPointer<char> GameText::buffer(std::uint32_t id, std::uint32_t capacity)
    {
        std::scoped_lock lock(m_Mutex);
        if (capacity == 0 || m_Rows.contains(id))
        {
            return nullptr;
        }
        std::atomic<const Buffer*>& bucket = m_Buckets[id % m_Buckets.size()];
        for (const Buffer* buffer = bucket.load(std::memory_order_relaxed); buffer; buffer = buffer->Next)
        {
            if (buffer->ID == id)
            {
                return buffer->Capacity == capacity ? buffer->Text : nullptr;
            }
        }
        const GPointer<char> text = GAllocator::allocate<char>(capacity);
        if (!text)
        {
            return nullptr;
        }
        *text = '\0';
        const Buffer& added = m_Buffers.emplace_front(Buffer{ id, capacity, text, bucket.load(std::memory_order_relaxed) });
        bucket.store(&added, std::memory_order_release);
        return text;
    }

    GPointer<const char> GameText::lookup(std::uint32_t id, GPointer<const char> original)
    {
        for (const Buffer* buffer = m_Buckets[id % m_Buckets.size()].load(std::memory_order_acquire); buffer; buffer = buffer->Next)
        {
            if (buffer->ID == id)
            {
                return buffer->Text;
            }
        }
        const auto found = m_Rows.find(id);
        if (found == m_Rows.end() || (!original && !found->second.Literal))
        {
            return original;
        }
        Row& row = found->second;
        const GPointer<const char> replacement = row.Expansion ? substitute(id, *row.Expansion, original) : text(row);
        return replacement ? replacement : original;
    }

    GPointer<const char> GameText::text(Row& row)
    {
        const std::uint64_t revision = row.Literal ? 1 : m_Catalog.revision();
        if (row.Revision.load(std::memory_order_acquire) == revision)
        {
            return GPointer<const char>(row.Text.load(std::memory_order_relaxed));
        }
        std::scoped_lock lock(m_Mutex);
        bool found = row.Literal.has_value();
        const std::string value = row.Literal ? *row.Literal : m_Catalog.text({}, row.Key, {}, found);
        if (!found || value.empty())
        {
            return nullptr;
        }
        const GPointer<const char> stored = store(value);
        if (stored)
        {
            row.Text.store(stored.address(), std::memory_order_relaxed);
            row.Revision.store(revision, std::memory_order_release);
        }
        return stored;
    }

    GPointer<const char> GameText::substitute(std::uint32_t id, BoundSubstitution& row, GPointer<const char> original)
    {
        const std::string_view argument = row.Rule.Argument ? row.Rule.Argument(id) : std::string_view();
        if (row.Rule.Argument && argument.empty())
        {
            return nullptr;
        }
        const std::string_view source(original.get());
        std::scoped_lock lock(m_Mutex);
        const std::uint64_t revision = m_Catalog.revision();
        if (row.Source == source && row.Argument == argument && row.Revision == revision)
        {
            return row.Text;
        }
        const std::string formatted = row.Rule.Format(source, argument);
        const GPointer<const char> replacement = formatted == source ? nullptr : store(formatted);
        if (formatted != source && !replacement)
        {
            return nullptr;
        }
        row.Revision = revision;
        row.Source = source;
        row.Argument = argument;
        row.Text = replacement;
        return replacement;
    }

    GPointer<const char> GameText::store(const std::string& value)
    {
        GPointer<char>& stored = m_Strings[value];
        if (!stored)
        {
            stored = GAllocator::allocate<char>(static_cast<std::uint32_t>(value.size() + 1));
            if (!stored)
            {
                return nullptr;
            }
            std::memcpy(stored.get(), value.c_str(), value.size() + 1);
        }
        return stored;
    }
}
