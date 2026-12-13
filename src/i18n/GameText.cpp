#include <foundry/i18n/GameText.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/i18n/Catalog.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

#include <cstring>

namespace foundry::i18n
{
    namespace
    {
        /// Title string lookup returning a guest string or null for an unknown ID.
        ///
        /// @note BLACK calls StringTable::Lookup as thiscall with the table in ECX and the ID on the stack.
        using LookupSignature = GPointer<const char>(InRegister<bjit::guest::Register::ECX, bjit::guest::Address>, std::uint32_t);
    }

    GameText::~GameText()
    {
        for (const auto& [text, stored] : strings)
        {
            GAllocator::Free(stored);
        }
        for (const Buffer& buffer : buffers)
        {
            GAllocator::Free(buffer.Text);
        }
    }

    bool GameText::Hook(HookGroup& hooks)
    {
        hooked = hooks.HookFunction(black::StringTable::Lookup, [this](GOriginal<LookupSignature>& original, bjit::guest::Address table, std::uint32_t id)
        {
            return this->Lookup(id, original(table, id));
        });
        if (!hooked)
        {
            Logger::Warn("i18n: string replacement disabled: StringTable::lookup not found");
        }
        return hooked;
    }

    bool GameText::Bind(std::uint32_t id, std::string key)
    {
        if (key.empty())
        {
            return false;
        }
        const auto [row, inserted] = rows.try_emplace(id);
        if (inserted)
        {
            row->second.Key = std::move(key);
        }
        return inserted;
    }

    bool GameText::BindLiteral(std::uint32_t id, std::string text)
    {
        if (text.empty())
        {
            return false;
        }
        const auto [row, inserted] = rows.try_emplace(id);
        if (inserted)
        {
            row->second.Literal = std::move(text);
        }
        return inserted;
    }

    bool GameText::BindSubstitution(std::span<const std::uint32_t> ids, Substitution substitution)
    {
        if (!substitution.Format)
        {
            return false;
        }
        for (const std::uint32_t id : ids)
        {
            const auto [row, inserted] = rows.try_emplace(id);
            if (!inserted)
            {
                return false;
            }
            row->second.Expansion.emplace(BoundSubstitution{ substitution, {}, {}, nullptr, 0 });
        }
        return true;
    }

    GPointer<char> GameText::GetBuffer(std::uint32_t id, std::uint32_t capacity)
    {
        std::scoped_lock lock(mutex);
        if (capacity == 0 || rows.contains(id))
        {
            return nullptr;
        }
        std::atomic<const Buffer*>& bucket = buckets[id % buckets.size()];
        for (const Buffer* buffer = bucket.load(std::memory_order_relaxed); buffer; buffer = buffer->Next)
        {
            if (buffer->ID == id)
            {
                return buffer->Capacity == capacity ? buffer->Text : nullptr;
            }
        }
        const GPointer<char> text = GAllocator::Allocate<char>(capacity);
        if (!text)
        {
            return nullptr;
        }
        *text = '\0';
        const Buffer& added = buffers.emplace_front(Buffer{ id, capacity, text, bucket.load(std::memory_order_relaxed) });
        bucket.store(&added, std::memory_order_release);
        return text;
    }

    GPointer<const char> GameText::Lookup(std::uint32_t id, GPointer<const char> original)
    {
        for (const Buffer* buffer = buckets[id % buckets.size()].load(std::memory_order_acquire); buffer; buffer = buffer->Next)
        {
            if (buffer->ID == id)
            {
                return buffer->Text;
            }
        }
        const auto found = rows.find(id);
        if (found == rows.end() || (!original && !found->second.Literal))
        {
            return original;
        }
        Row& row = found->second;
        const GPointer<const char> replacement = row.Expansion ? Substitute(id, *row.Expansion, original) : Text(row);
        return replacement ? replacement : original;
    }

    GPointer<const char> GameText::Text(Row& row)
    {
        const std::uint64_t revision = row.Literal ? 1 : catalog.GetRevision();
        if (row.Revision.load(std::memory_order_acquire) == revision)
        {
            return GPointer<const char>(row.Text.load(std::memory_order_relaxed));
        }
        std::scoped_lock lock(mutex);
        bool found = row.Literal.has_value();
        const std::string value = row.Literal ? *row.Literal : catalog.GetText({}, row.Key, {}, found);
        if (!found || value.empty())
        {
            return nullptr;
        }
        const GPointer<const char> stored = Store(value);
        if (stored)
        {
            row.Text.store(stored.GetAddress(), std::memory_order_relaxed);
            row.Revision.store(revision, std::memory_order_release);
        }
        return stored;
    }

    GPointer<const char> GameText::Substitute(std::uint32_t id, BoundSubstitution& row, GPointer<const char> original)
    {
        const std::string_view argument = row.Rule.Argument ? row.Rule.Argument(id) : std::string_view();
        if (row.Rule.Argument && argument.empty())
        {
            return nullptr;
        }
        const std::string_view source(original.Get());
        std::scoped_lock lock(mutex);
        const std::uint64_t revision = catalog.GetRevision();
        if (row.Source == source && row.Argument == argument && row.Revision == revision)
        {
            return row.Text;
        }
        const std::string formatted = row.Rule.Format(source, argument);
        const GPointer<const char> replacement = formatted == source ? nullptr : Store(formatted);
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

    GPointer<const char> GameText::Store(const std::string& value)
    {
        GPointer<char>& stored = strings[value];
        if (!stored)
        {
            stored = GAllocator::Allocate<char>(static_cast<std::uint32_t>(value.size() + 1));
            if (!stored)
            {
                return nullptr;
            }
            std::memcpy(stored.Get(), value.c_str(), value.size() + 1);
        }
        return stored;
    }
}
