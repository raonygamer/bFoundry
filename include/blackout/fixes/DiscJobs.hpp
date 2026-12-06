#pragma once

#include <blackout/Export.hpp>

namespace blackout
{
    class HookGroup;
}

namespace blackout::fixes
{
    // BLACK's disc thread (0x1FBD80) runs a table of file jobs each vertical blank, and
    // runs a job once it finds the job's pending flag set. The sound streams (0x141160,
    // 0x147C83, 0x147D74) and the general posts (0x1F36FC, 0x1F36AD) post a close or a
    // read by setting the flag before they write the job. The console's one processor never
    // runs the disc thread between those stores. Here it runs on a processor of its own, and
    // can run the job as it was before: a close then calls the callback the job held
    // before and stays unfinished, and sound streaming, and with it a level's load, waits
    // for it forever. A read could start with the last read's buffer and offset. The job is
    // now written before its flag.
    BLACKOUT_API void postDiscJobsInOrder(HookGroup& hooks);
}
