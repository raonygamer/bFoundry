#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Publishes both ends of a sound bank read after the last write to its file slot.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK reads a 2 KiB header, then posts the rest of the dictionary in the
    ///       same slot as soon as the first read reports completion. If the worker still
    ///       owns the cursor, it can advance the next read past its destination and the
    ///       loader attempts to relocate an empty sector at 0x7F56D.
    FOUNDRY_API void OrderBankReads(HookGroup& hooks);
}
