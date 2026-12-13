#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptValue.hpp>

#include <foundry/GPointer.hpp>

#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace foundry::apt
{
    /// Interns EAStringC names in title memory so Apt can retain them.
    ///
    /// @note Use on the title's main thread and destroy only after the title stops. Apt adjusts their reference
    ///       counts, pinned high enough to prevent reclamation before then.
    class FOUNDRY_API NameTable
    {
    public:
        /// Starts with no guest allocations.
        NameTable() = default;
        /// Keeps ownership of interned buffers with one table.
        NameTable(const NameTable&) = delete;
        /// Keeps ownership of interned buffers with one table.
        NameTable& operator=(const NameTable&) = delete;
        /// Releases the guest allocations after Apt has stopped.
        ~NameTable();

        /// Returns the existing name or creates it once in the guest heap.
        ///
        /// @param name Bytes to intern, copied on first use.
        /// @return The name until table destruction, or null on allocation failure or a length above 65535 bytes.
        GPointer<const EAString> Intern(std::string_view name);

        /// Locates the C string inside a guest name.
        ///
        /// @param name Name returned by Intern.
        /// @return A guest pointer sharing the buffer's lifetime, or null if the name or buffer is missing.
        static GPointer<const char> Text(GPointer<const EAString> name) noexcept;

    private:
        /// Exact spellings mapped to the single allocation owned for each.
        std::map<std::string, GPointer<const EAString>, std::less<>> names;
    };
}
