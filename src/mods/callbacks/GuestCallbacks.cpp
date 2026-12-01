#include "GuestCallbacks.hpp"
#include <array>
#include <blackout/Context.hpp>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace mods
{
    namespace
    {
        struct Binding
        {
            std::shared_ptr<void> Owner;
            const std::atomic<bool>& Active;
            blackout::GuestCallbackBody Body;
        };

        struct Slot
        {
            blackout::GuestCallbackLayout Layout{};
            std::atomic<std::shared_ptr<Binding>> Current;

            void invoke(X86Context& cpu, std::uint8_t* base) const
            {
                blackout::GuestCallResult result{};
                auto binding = Current.load();
                if (binding && binding->Active.load())
                {
                    try
                    {
                        binding->Body(base + cpu.esp + sizeof(std::uint32_t), result);
                    }
                    catch (...)
                    {
                        result = {};
                    }
                }
                cpu.esp += sizeof(std::uint32_t);
                if (Layout.Cleanup == blackout::GuestStackCleanup::Callee)
                    cpu.esp += Layout.StackBytes;
                switch (Layout.Result)
                {
                case blackout::GuestReturn::Integer64:
                    cpu.edx = static_cast<std::uint32_t>(result.Integer >> 32);
                    [[fallthrough]];
                case blackout::GuestReturn::Integer32:
                    cpu.eax = static_cast<std::uint32_t>(result.Integer);
                    break;
                case blackout::GuestReturn::Floating:
                    cpu.top = (cpu.top - 1) & 7;
                    cpu.st[cpu.top] = result.Floating;
                    break;
                case blackout::GuestReturn::Void:
                    break;
                }
            }
        };

        // Guest structures can retain copies indefinitely. Retired addresses keep their
        // original return convention and can never dispatch to a different registration.
        std::array<Slot, 1024> s_Slots;
        std::unordered_map<std::uint32_t, std::size_t> s_Addresses;
        std::mutex s_Mutex;
        struct Bridge
        {
            blackout::RuntimeGuestEntry Entry;
            blackout::GuestFunction Function;
        };

        template <std::size_t Index>
        void EnterGuest(X86Context& cpu, std::uint8_t* base)
        {
            s_Slots[Index].invoke(cpu, base);
        }

        template <std::size_t Index>
        void EnterFromMod(X86Context* cpu, std::uint8_t* base)
        {
            EnterGuest<Index>(*cpu, base);
        }

        template <std::size_t... Index>
        constexpr auto Bridges(std::index_sequence<Index...>)
        {
            return std::array<Bridge, sizeof...(Index)>{ Bridge{ EnterGuest<Index>, EnterFromMod<Index> }... };
        }
        constexpr auto s_Bridges = Bridges(std::make_index_sequence<s_Slots.size()>{});
    }

    std::uint32_t GuestCallbacks::add(decltype(blackout::RuntimeHost::ExposeGuestEntry) expose, blackout::GuestCallbackLayout layout, blackout::GuestCallbackBody body, const std::shared_ptr<void>& owner, const std::atomic<bool>& active)
    {
        if (!expose || !body || !owner || layout.StackBytes % 4 || layout.Cleanup > blackout::GuestStackCleanup::Callee || layout.Result > blackout::GuestReturn::Floating)
            return 0;
        std::lock_guard lock(s_Mutex);
        auto index = s_Addresses.size();
        if (index == s_Slots.size())
            return 0;
        auto binding = std::make_shared<Binding>(Binding{ owner, active, body });
        auto address = expose(s_Bridges[index].Entry);
        if (!address || !s_Addresses.emplace(address, index).second)
            return 0;
        s_Slots[index].Layout = layout;
        s_Slots[index].Current.store(std::move(binding));
        return address;
    }

    void GuestCallbacks::remove(std::uint32_t address)
    {
        std::lock_guard lock(s_Mutex);
        if (auto it = s_Addresses.find(address); it != s_Addresses.end())
            s_Slots[it->second].Current.store(nullptr);
    }

    blackout::GuestFunction GuestCallbacks::resolve(std::uint32_t address)
    {
        std::lock_guard lock(s_Mutex);
        auto it = s_Addresses.find(address);
        return it == s_Addresses.end() ? nullptr : s_Bridges[it->second].Function;
    }
}
