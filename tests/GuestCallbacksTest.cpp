#include "mods/callbacks/GuestCallbacks.hpp"
#include <array>
#include <blackout/Context.hpp>
#include <blackout/GCallback.hpp>
#include <cassert>
#include <cstring>
#include <latch>
#include <thread>
#include <vector>

namespace
{
    std::vector<blackout::RuntimeGuestEntry> s_Entries;
    std::atomic<bool> s_Active{ true };
    std::shared_ptr<void> s_Owner = std::make_shared<int>(42);
    std::latch s_Entered{ 1 }, s_Return{ 1 };

    std::uint32_t Expose(blackout::RuntimeGuestEntry entry)
    {
        s_Entries.push_back(entry);
        return static_cast<std::uint32_t>(s_Entries.size());
    }
    blackout::Handle Register(void*, blackout::GuestCallbackLayout layout, blackout::GuestCallbackBody body, std::uint32_t* address)
    {
        *address = mods::GuestCallbacks::add(Expose, layout, body, s_Owner, s_Active);
        return *address;
    }
    std::uint64_t Combine(std::int8_t x, double y, blackout::GPointer<int> p, bool enabled)
    {
        assert(x == -2 && y == 1.5 && p.address() == 92 && enabled);
        return 0xABCDEFFF12345678ull;
    }
    double Number() noexcept
    {
        return -2.75;
    }
    std::uint32_t Throw()
    {
        throw 42;
    }
    void Hold()
    {
        s_Entered.count_down();
        s_Return.wait();
    }
}
int main()
{
    blackout::ModAPI api{};
    api.Size = offsetof(blackout::ModAPI, RegisterGuestCallback);
    api.RegisterGuestCallback = Register;
    assert(!blackout::RegisterGuestCallback<&Number>(api));
    api.Size = sizeof(api);
    auto combined = blackout::RegisterGuestCallback<&Combine>(api, blackout::GuestStackCleanup::Callee);
    assert(combined);
    std::array<std::uint8_t, 64> memory{};
    std::array<std::uint32_t, 5> args{ 0xfffffffe, 0, 0x3ff80000, 92, 1 };
    std::memcpy(memory.data() + 8, args.data(), sizeof(args));
    X86Context cpu{};
    cpu.esp = 4;
    cpu.esi = 0x12345678;
    s_Entries.at(combined.Function.address() - 1)(cpu, memory.data());
    assert(cpu.esp == 28 && cpu.eax == 0x12345678 && cpu.edx == 0xABCDEFFF && cpu.esi == 0x12345678);
    mods::GuestCallbacks::remove(combined.Function.address());
    auto floating = blackout::RegisterGuestCallback<&Number>(api);
    assert(floating && floating.Function != nullptr && floating.Function.address() != combined.Function.address());
    cpu.esp = 4;
    mods::GuestCallbacks::resolve(combined.Function.address())(&cpu, memory.data());
    assert(cpu.esp == 28 && cpu.eax == 0 && cpu.edx == 0);
    cpu.esp = 4;
    mods::GuestCallbacks::resolve(floating.Function.address())(&cpu, memory.data());
    assert(cpu.esp == 8 && cpu.top == 7 && cpu.st[7] == -2.75);
    s_Active = false;
    mods::GuestCallbacks::resolve(floating.Function.address())(&cpu, memory.data());
    assert(cpu.esp == 12 && cpu.top == 6 && cpu.st[6] == 0.0);
    mods::GuestCallbacks::remove(floating.Function.address());
    s_Active = true;
    auto throwing = blackout::RegisterGuestCallback<&Throw>(api);
    cpu.eax = 1;
    mods::GuestCallbacks::resolve(throwing.Function.address())(&cpu, memory.data());
    assert(cpu.esp == 16 && cpu.eax == 0);
    mods::GuestCallbacks::remove(throwing.Function.address());
    auto holding = blackout::RegisterGuestCallback<&Hold>(api);
    auto weak = std::weak_ptr(s_Owner);
    std::thread inFlight([&]
    {
        mods::GuestCallbacks::resolve(holding.Function.address())(&cpu, memory.data());
    });
    s_Entered.wait();
    mods::GuestCallbacks::remove(holding.Function.address());
    s_Owner.reset();
    assert(!weak.expired());
    s_Return.count_down();
    inFlight.join();
    assert(weak.expired() && cpu.esp == 20);

    // Retiring every entry must never allow an escaped address to acquire a new target.
    s_Owner = std::make_shared<int>(43);
    while (s_Entries.size() < 1024)
    {
        const auto next = blackout::RegisterGuestCallback<&Number>(api);
        assert(next);
        mods::GuestCallbacks::remove(next.Function.address());
    }
    assert(!blackout::RegisterGuestCallback<&Number>(api));
    cpu.esp = 4;
    mods::GuestCallbacks::resolve(combined.Function.address())(&cpu, memory.data());
    assert(cpu.esp == 28 && cpu.eax == 0 && cpu.edx == 0);
}
