#include <foundry/host/platform/SDLSession.hpp>

namespace foundry::host::platform
{
    void QuitSubsystem(SDL_InitFlags subsystem)
    {
        SDL_QuitSubSystem(subsystem);
        if (SDL_WasInit(0) == 0)
        {
            SDL_Quit();
        }
    }
}
