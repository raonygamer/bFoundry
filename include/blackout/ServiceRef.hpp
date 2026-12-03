#pragma once
#include <blackout/ModAPI.hpp>
#include <utility>

namespace blackout
{
    // Pins a provider while it lives: a local for one call, or a member between BlackoutLoad and BlackoutUnload.
    // The referenced ModAPI must outlive the lease. Call reset() from BlackoutUnload for a lease with static storage.
    template <class T>
    class ServiceRef
    {
    public:
        ServiceRef() = default;

        ServiceRef(const ModAPI& api, const char* name) :
            m_API(&api),
            m_Lease(api.acquireService(name))
        {
        }

        ServiceRef(const ServiceRef&) = delete;
        ServiceRef& operator=(const ServiceRef&) = delete;

        ServiceRef(ServiceRef&& other) noexcept :
            m_API(std::exchange(other.m_API, nullptr)),
            m_Lease(std::exchange(other.m_Lease, {}))
        {
        }

        ServiceRef& operator=(ServiceRef&& other) noexcept
        {
            if (this != &other)
            {
                reset();
                m_API = std::exchange(other.m_API, nullptr);
                m_Lease = std::exchange(other.m_Lease, {});
            }
            return *this;
        }

        ~ServiceRef()
        {
            reset();
        }

        void reset()
        {
            if (m_Lease.Token)
                m_API->releaseService(m_Lease);
            m_Lease = {};
        }

        explicit operator bool() const
        {
            return m_Lease.Interface != nullptr;
        }

        const T* operator->() const
        {
            return static_cast<const T*>(m_Lease.Interface);
        }

        const T& operator*() const
        {
            return *operator->();
        }

    private:
        const ModAPI* m_API{};
        ServiceLease m_Lease{};
    };
}
