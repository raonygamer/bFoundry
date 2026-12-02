#pragma once
#include "InputValue.hpp"
#include <array>
#include <atomic>
#include <blackout/ServiceRef.hpp>
#include <mutex>

namespace input
{
    template <class Control>
    class InputPreferences
    {
        static constexpr std::size_t s_Count = static_cast<std::size_t>(Control::Count);

    public:
        explicit InputPreferences(const InputValue (&fields)[s_Count]) :
            m_Fields(fields)
        {
        }

        bool load(const blackout::ModAPI& api)
        {
            blackout::ServiceRef<blackout::Preferences> service(api, blackout::PreferencesService);
            if (!service)
                return false;
            // The host owns this table for the process lifetime.
            m_Store = &*service;
            std::lock_guard lock(m_Mutex);
            blackout::Preference entries[s_Count];
            for (std::size_t i = 0; i < s_Count; ++i) entries[i] = m_Fields[i].Default;
            m_Store->read(entries);
            const auto horizontal = static_cast<std::size_t>(Control::Horizontal), vertical = static_cast<std::size_t>(Control::Vertical);
            m_Fields[horizontal].validate(entries[horizontal]);
            // Older profiles used the horizontal setting for both axes.
            blackout::Preference legacy[]{ blackout::Preference::floating(entries[vertical].Key, entries[horizontal].asFloat()) };
            m_Store->read(legacy);
            entries[vertical] = legacy[0];
            for (std::size_t i = 0; i < s_Count; ++i)
            {
                m_Fields[i].validate(entries[i]);
                m_Values[i].store(entries[i].Value, std::memory_order_relaxed);
            }
            m_Store->write(entries);
            return true;
        }

        blackout::Preference read(Control control) const
        {
            const auto i = static_cast<std::size_t>(control);
            auto entry = m_Fields[i].Default;
            entry.Value = m_Values[i].load(std::memory_order_relaxed);
            return entry;
        }

        void look(float& x, float& y, bool aiming) const
        {
            x *= float(read(aiming ? Control::AimHorizontal : Control::Horizontal).asFloat());
            y *= float(read(aiming ? Control::AimVertical : Control::Vertical).asFloat());
        }

        void value(int index, int step, char* text, std::size_t size)
        {
            if (static_cast<std::size_t>(index) >= s_Count || !text || !size)
                return;
            std::lock_guard lock(m_Mutex);
            auto entry = read(static_cast<Control>(index));
            m_Fields[index].describe(entry, step, text, size);
            if (step)
            {
                m_Store->write(entry);
                m_Values[index].store(entry.Value, std::memory_order_relaxed);
            }
        }

        void reset()
        {
            std::lock_guard lock(m_Mutex);
            blackout::Preference entries[s_Count];
            for (std::size_t i = 0; i < s_Count; ++i)
            {
                entries[i] = m_Fields[i].Default;
                m_Values[i].store(entries[i].Value, std::memory_order_relaxed);
            }
            m_Store->write(entries);
        }

    private:
        const InputValue (&m_Fields)[s_Count];
        const blackout::Preferences* m_Store{};
        std::array<std::atomic<std::int64_t>, s_Count> m_Values{};
        std::mutex m_Mutex;
    };
}
