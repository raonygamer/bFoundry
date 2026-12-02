#pragma once
#include <atomic>
#include <blackout/GuestProbe.hpp>
#include <memory>

namespace mods
{
    // Changes are serialized on the lifecycle thread. Dispatch may enter on any guest thread.
    struct GuestInterception
    {
        blackout::GuestFunction Replacement{};
        blackout::GuestCondition Condition{};
        blackout::GuestFunction Alternate{};
    };

    bool installHook(void* target, GuestInterception interception, blackout::GuestFunction* original, const std::shared_ptr<void>& owner, const std::atomic<bool>* active);
    void removeHook(void* target);
}
