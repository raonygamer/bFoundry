#pragma once

#include "hooks/OwnedHookGroup.hpp"

#include <filesystem>

namespace blackout
{
    // What the runtime adds to the game beyond fixing it, each as its settings ask: placed
    // as it is made, before the title runs, and removed as it is destroyed. Like the fixes,
    // each checks the game's code where it changes it, and is left out where it differs.
    class Features
    {
    public:
        // settings is the runtime's settings file, which gains the settings it lacks.
        Features(bjit::Recompiler& recompiler, const std::filesystem::path& settings);

    private:
        hooks::OwnedHookGroup m_Hooks;
    };
}
