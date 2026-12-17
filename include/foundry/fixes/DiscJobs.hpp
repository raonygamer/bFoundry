#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Publishes complete read and close parameters before the disc thread can consume them. Skips installation
    /// if a site or the stream close callback is missing.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK's disc thread (0x1FBD80) runs a table of file jobs each vertical blank, and runs a job once it
    ///       finds the job's pending flag set. The sound streams (0x141160, 0x147C83, 0x147D74) and the general
    ///       posts (0x1F36FC, 0x1F36AD) post a close or a read by setting the flag before they write the job. The
    ///       console's one processor never runs the disc thread between those stores. Here it runs on a processor
    ///       of its own, and can run the job as it was before: a close then calls the callback the job held
    ///       before and stays unfinished, and sound streaming, and with it a level's load, waits for it forever.
    ///       A read could start with the last read's buffer and offset. The job is now written before its flag.
    FOUNDRY_API void PostDiscJobsInOrder(HookGroup& hooks);

    /// Runs the disc thread's jobs without waiting for the display between them, if its loop matches.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK's disc thread runs one job, such as opening or reading a file, then waits for the next vertical
    ///       blank, even with more jobs posted. The console's one processor and its DVD drive hid the wait; here it
    ///       was most of a load.
    FOUNDRY_API void RunDiscJobsBackToBack(HookGroup& hooks);
}
