#pragma once

#include <foundry/Export.hpp>

#include <foundry/GPointer.hpp>

#include <array>
#include <atomic>
#include <cstdint>
#include <forward_list>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace foundry
{
    class HookGroup;
}

namespace foundry::i18n
{
    class Catalog;

    /// Replaces game strings by ID through a shared lookup hook. Replacements may come from the catalog,
    /// literals, mutable buffers or rules transforming the game's original.
    ///
    /// @note Bind static rows before the title runs. Create buffers on the title thread. Lookups may run on
    ///       multiple title threads.
    class FOUNDRY_API GameText
    {
    public:
        /// How an ID's string is rewritten: Argument, where there is one, gives what the rewrite depends on for
        /// the ID, none shown where it gives nothing; Format makes the string shown from the game's and that.
        struct Substitution
        {
            /// Optional ID-dependent value. An empty result skips substitution and a nonempty view must survive
            /// formatting.
            std::function<std::string_view(std::uint32_t id)> Argument;
            /// Builds a replacement from the game's string and argument under the cache lock.
            std::function<std::string(std::string_view original, std::string_view argument)> Format;
        };

        /// Creates an empty replacement table.
        ///
        /// @param source Catalog borrowed through shutdown.
        explicit GameText(const Catalog& source) noexcept :
            catalog(source)
        {
        }

        /// Keeps hook ownership and guest storage at stable addresses.
        GameText(const GameText&) = delete;
        /// Keeps hook ownership and guest storage at stable addresses.
        GameText& operator=(const GameText&) = delete;
        /// Releases all guest strings and buffers after title lookups have stopped.
        ~GameText();

        /// Intercepts black::StringTable::Lookup so bindings become visible.
        ///
        /// @param hooks Registration owner, which must remove the hook before this object is destroyed.
        /// @return False if the game lookup is unavailable.
        bool Hook(HookGroup& hooks);

        /// Checks whether replacements are active.
        ///
        /// @return True after successful hook installation.
        bool IsHooked() const noexcept
        {
            return hooked;
        }

        /// Uses a catalog key when the game supplies an original.
        ///
        /// @param id Game string table identifier.
        /// @param key Qualified catalog name.
        /// @return False for an empty key or an existing row.
        bool Bind(std::uint32_t id, std::string key);
        /// Overrides an ID even if the game supplies no original.
        ///
        /// @param id Game string table identifier.
        /// @param text Nonempty literal to store.
        /// @return False for empty text or an existing row.
        bool BindLiteral(std::uint32_t id, std::string text);
        /// Registers one rewrite rule for multiple original strings.
        ///
        /// @param ids Identifiers sharing the rewrite rule.
        /// @param substitution Callbacks copied to each new row.
        /// @return False for a missing formatter or duplicate ID. Rows inserted before a conflict remain bound.
        bool BindSubstitution(std::span<const std::uint32_t> ids, Substitution substitution);

        /// Allocates an initially empty guest buffer or reuses the existing one.
        ///
        /// @note Keep a terminator in the buffer and coordinate writes with the title's readers. Storage lasts
        ///       until teardown.
        /// @param id Game string table identifier.
        /// @param capacity Required bytes including the terminator.
        /// @return Null on zero or conflicting capacity, another kind of binding or allocation failure.
        GPointer<char> GetBuffer(std::uint32_t id, std::uint32_t capacity);

    private:
        /// Published entry in a stable chain of mutable replacements.
        struct Buffer
        {
            std::uint32_t ID;       ///< Original game string identifier.
            std::uint32_t Capacity; ///< Allocated bytes including room for the terminator.
            GPointer<char> Text;    ///< Writable guest string.
            const Buffer* Next;     ///< Previously published head for this ID bucket.
        };

        /// Cache of the inputs and result of a rewrite rule.
        struct BoundSubstitution
        {
            Substitution Rule;          ///< Callbacks shared by the IDs bound together.
            std::string Source;         ///< Last original string passed to the formatter.
            std::string Argument;       ///< Last computed argument.
            GPointer<const char> Text;  ///< Interned replacement, null when formatting left the text unchanged.
            std::uint64_t Revision = 0; ///< Catalog revision at which the formatter ran.
        };

        /// Replacement policy for a single game string ID.
        struct Row
        {
            std::optional<BoundSubstitution> Expansion; ///< Rewrite and cached result when substitution is selected.
            std::string Key;                            ///< Qualified catalog name for a translated row.
            std::optional<std::string> Literal;         ///< Fixed text even if the game has no string for the ID.
            /// Generation publishing the cached pointer, fixed at one for literals.
            std::atomic<std::uint64_t> Revision = 0;
            std::atomic<std::uint32_t> Text = 0; ///< Guest address published before the matching revision.
        };

        /// Resolves a mutable buffer before consulting fixed bindings.
        ///
        /// @param id Game string table identifier.
        /// @param original Borrowed result from the title's lookup.
        /// @return Borrowed replacement or @p original if unavailable.
        GPointer<const char> Lookup(std::uint32_t id, GPointer<const char> original);
        /// Refreshes a literal or catalog row when its revision is stale.
        ///
        /// @param row Bound row with a literal or catalog key.
        /// @return Interned guest string or null for missing, empty or unallocatable text.
        GPointer<const char> Text(Row& row);
        /// Refreshes a rewrite when its source, argument or catalog revision changes.
        ///
        /// @param id Game string table identifier.
        /// @param row Rule and cached expansion for this ID.
        /// @param original Borrowed result from the title's lookup.
        /// @return Guest replacement or null to retain the original on missing input, unchanged text or
        ///         allocation failure.
        GPointer<const char> Substitute(std::uint32_t id, BoundSubstitution& row, GPointer<const char> original);
        /// Interns a null-terminated copy while the cache lock is held.
        ///
        /// @param value Text to copy or reuse.
        /// @return Stable guest address through teardown, or null on allocation failure.
        GPointer<const char> Store(const std::string& value);

        const Catalog& catalog;            ///< Source of localized patterns and cache invalidations.
        bool hooked = false;               ///< Whether the game's string lookup was intercepted.
        std::map<std::uint32_t, Row> rows; ///< ID bindings fixed before concurrent lookups begin.
        std::mutex mutex;                  ///< Serializes allocations, cache updates and buffer publication.
        /// Unique guest allocations by replacement contents.
        std::map<std::string, GPointer<char>, std::less<>> strings;
        /// The buffers, by ID modulo the buckets: lists the lookup reads without a lock.
        std::forward_list<Buffer> buffers;
        /// Atomic chain heads indexed by ID modulo the bucket count.
        std::array<std::atomic<const Buffer*>, 256> buckets = {};
    };
}
