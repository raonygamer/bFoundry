#include "GuestCallbacks.hpp"
#include <blackout/Context.hpp>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>
#include <utility>
#include <vector>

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

        std::shared_mutex s_Mutex;
        std::vector<blackout::GuestCallbackLayout> s_Layouts;
        std::unordered_map<std::uint32_t, Binding> s_Bindings;
        thread_local std::uint32_t s_DirectAddress{};

        class DirectCall
        {
        public:
            explicit DirectCall(std::uint32_t address) :
                m_Previous(std::exchange(s_DirectAddress, address))
            {
            }

            ~DirectCall()
            {
                s_DirectAddress = m_Previous;
            }

        private:
            std::uint32_t m_Previous;
        };
    }

    std::uint32_t GuestCallbacks::add(blackout::GuestCallbackLayout layout, blackout::GuestCallbackBody body, const std::shared_ptr<void>& owner, const std::atomic<bool>& active)
    {
        if (!body || !owner || layout.StackBytes % 4 || layout.Cleanup > blackout::GuestStackCleanup::Callee || layout.Result > blackout::GuestReturn::Floating)
            return 0;
        std::unique_lock lock(s_Mutex);
        if (s_Layouts.size() >= End - Begin)
            return 0;
        const auto address = Begin + static_cast<std::uint32_t>(s_Layouts.size());
        s_Layouts.push_back(layout);
        try
        {
            s_Bindings.emplace(address, Binding{ owner, active, body });
        }
        catch (...)
        {
            s_Layouts.pop_back();
            throw;
        }
        return address;
    }

    void GuestCallbacks::remove(std::uint32_t address)
    {
        std::unique_lock lock(s_Mutex);
        auto binding = s_Bindings.extract(address);
        lock.unlock();
    }

    bool GuestCallbacks::issued(std::uint32_t address)
    {
        std::shared_lock lock(s_Mutex);
        return address - Begin < s_Layouts.size();
    }

    bool GuestCallbacks::dispatch(std::uint32_t address, X86Context& cpu, std::uint8_t* base)
    {
        blackout::GuestCallbackLayout layout;
        std::shared_ptr<void> owner;
        blackout::GuestCallbackBody body{};
        {
            std::shared_lock lock(s_Mutex);
            const auto index = address - Begin;
            if (index >= s_Layouts.size())
                return false;
            layout = s_Layouts[index];
            if (auto found = s_Bindings.find(address); found != s_Bindings.end() && found->second.Active.load())
            {
                owner = found->second.Owner;
                body = found->second.Body;
            }
        }
        cpu.last_icall = address;
        blackout::GuestCallResult result{};
        if (body)
        {
            try
            {
                body(base + cpu.esp + sizeof(std::uint32_t), result);
            }
            catch (...)
            {
                result = {};
            }
        }
        cpu.esp += sizeof(std::uint32_t);
        if (layout.Cleanup == blackout::GuestStackCleanup::Callee)
            cpu.esp += layout.StackBytes;
        switch (layout.Result)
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
        return true;
    }

    bool GuestCallbacks::invoke(const blackout::RuntimeGuest& guest, std::uint32_t address, const std::uint32_t* words, std::size_t count, blackout::GuestCallResult* result, const blackout::GuestRegisterArgument* registers, std::size_t registerCount)
    {
        if (!issued(address))
            return false;
        DirectCall call(address);
        return guest.invoke([](X86Context* cpu, std::uint8_t* base)
        {
            dispatch(s_DirectAddress, *cpu, base);
        }, words, count, result, registers, registerCount);
    }
}
