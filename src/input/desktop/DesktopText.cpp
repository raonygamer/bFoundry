#include "DesktopText.hpp"

namespace input
{
    DesktopText DesktopText::s_Instance;

    const blackout::TextInput& DesktopText::service()
    {
        static constexpr blackout::TextInput s_Text{ [](bool enabled)
        {
            s_Instance.capture(enabled);
        }, [](char16_t* unit)
        {
            return s_Instance.read(unit);
        } };
        return s_Text;
    }

    bool DesktopText::active()
    {
        return s_Instance.m_Enabled.load();
    }

    void DesktopText::clear()
    {
        std::lock_guard lock(s_Instance.m_Mutex);
        s_Instance.m_Count = 0;
    }

    void DesktopText::push(unsigned value)
    {
        auto& queue = s_Instance;
        if (value > 0xffff || !active())
            return;
        std::lock_guard lock(queue.m_Mutex);
        if (queue.m_Enabled && queue.m_Count < queue.m_Buffer.size())
        {
            queue.m_Buffer[(queue.m_Head + queue.m_Count) % queue.m_Buffer.size()] = static_cast<char16_t>(value);
            ++queue.m_Count;
        }
    }

    void DesktopText::capture(bool enabled)
    {
        if (m_Enabled.load() == enabled)
            return;
        std::lock_guard lock(m_Mutex);
        m_Count = 0;
        m_Enabled.store(enabled);
    }

    bool DesktopText::read(char16_t* unit)
    {
        std::lock_guard lock(m_Mutex);
        if (!unit || !m_Count)
            return false;
        *unit = m_Buffer[m_Head];
        m_Head = (m_Head + 1) % m_Buffer.size();
        --m_Count;
        return true;
    }
}
