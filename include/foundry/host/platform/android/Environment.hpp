#pragma once

#include <foundry/Export.hpp>

/// Android services supplied by the running activity.
namespace foundry::host::platform::android
{
    /// Gets the JNI environment for the calling thread, attaching it for its lifetime if necessary.
    ///
    /// @return Thread-local JNIEnv pointer, or null without an activity VM. Never share across threads.
    FOUNDRY_API void* GetJNIEnvironment() noexcept;
}
