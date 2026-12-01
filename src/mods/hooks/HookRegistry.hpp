#pragma once
#include <atomic>
#include <blackout/ModAPI.hpp>
#include <memory>

namespace mods
{
    // Changes are serialized on the lifecycle thread. Dispatch may enter on any guest thread.
    bool installHook(void* target, blackout::GuestFunction replacement, blackout::GuestFunction* original, const std::shared_ptr<void>& owner, const std::atomic<bool>* active);
    void removeHook(void* target);
}
