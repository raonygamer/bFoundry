#include <runner/Run.hpp>

// On Android, SDL's activity loads libmain.so and calls its main, which SDL_main.h renames
// to SDL_main.
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_messagebox.h>

/// Enters bRunner from the SDL activity through the SDL_main entry point in libmain.so.
///
/// @param argc Argument count supplied by SDL.
/// @param argv Arguments for this launch.
/// @return Exit status of the run.
int main(int argc, char** argv)
{
    return runner::Run(argc, argv, [](const char* message)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "bRunner", message, nullptr);
    });
}
