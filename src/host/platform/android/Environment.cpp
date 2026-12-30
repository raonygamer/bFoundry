#include <foundry/host/platform/android/Environment.hpp>

#include <SDL3/SDL.h>

namespace foundry::host::platform::android
{
    void* GetJNIEnvironment() noexcept
    {
        return SDL_GetAndroidJNIEnv();
    }

    void* GetJNIActivity() noexcept
    {
        return SDL_GetAndroidActivity();
    }
}
