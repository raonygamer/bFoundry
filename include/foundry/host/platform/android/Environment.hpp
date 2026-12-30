#pragma once

#include <foundry/Export.hpp>

/// Android services supplied by the running activity.
namespace foundry::host::platform::android
{
    /// Gets the JNI environment for the calling thread, attaching it for its lifetime if necessary.
    ///
    /// @return Thread-local JNIEnv pointer, or null without an activity VM. Never share across threads.
    FOUNDRY_API void* GetJNIEnvironment() noexcept;

    /// @return A thread-local JNI reference to the active Android activity, or null during shutdown.
    /// @note Use within a local frame or delete the reference on the originating thread.
    FOUNDRY_API void* GetJNIActivity() noexcept;
}
