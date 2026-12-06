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
    // Names for Apt, as EAStringC objects in the game's heap, each made once and kept: Apt
    // takes and drops references to them as to its own, while their counts start so high
    // that it never frees them. Freed when the table goes, once the title has stopped, so
    // that what Apt keeps of them stays valid while it runs. Used from the thread that runs
    // Apt, the title's main thread.
    class FOUNDRY_API NameTable
    {
    public:
        NameTable() = default;
        NameTable(const NameTable&) = delete;
        NameTable& operator=(const NameTable&) = delete;
        ~NameTable();

        // The EAStringC holding name, or null where the game's heap has no room or name is
        // longer than an EAStringC holds.
        GPointer<const EAString> intern(std::string_view name);

        // Its text, as a C string in title memory.
        static GPointer<const char> text(GPointer<const EAString> name) noexcept;

    private:
        std::map<std::string, GPointer<const EAString>, std::less<>> m_Names;
    };
}
