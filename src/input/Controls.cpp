#include <blackout/input/Controls.hpp>

#include <blackout/settings/Settings.hpp>

#include <brunner/Input.hpp>

namespace blackout::input
{
    Controls::Controls(brunner::Input& input, Settings& settings, const GSymbolTable& symbols) :
        m_Input(input),
        m_Keys(input, m_Device),
        m_KeyboardSettings(settings),
        m_ControllerSettings(settings),
        m_Mapping(m_Keys, m_KeyboardSettings, settings),
        m_Pad(m_Keys, m_Mapping),
        m_Window(input, m_Device, m_Keys, m_Pad),
        m_TriggerSettings(settings),
        m_Triggers(input, m_TriggerSettings),
        m_Gyro(settings),
        m_Bindings(
            settings,
            [this]
    {
        return m_Ports.pressed();
    },
            [this]
    {
        return m_Keys.held(keys::Escape);
    }
        ),
        m_Ports(input, { m_Device, m_Bindings, m_Triggers, m_ControllerSettings, m_Pad, m_Window, m_Gyro }),
        m_Artwork(m_Ports, m_Bindings),
        m_Camera({ m_Device, m_Window, m_Gyro, m_Triggers, m_KeyboardSettings, m_ControllerSettings }),
        m_Pointer(symbols, m_Window, m_Pad),
        m_ProfileKeyboard(symbols, m_Window)
    {
    }

    Controls::~Controls()
    {
        m_Input.setControllerFilter(nullptr);
        m_Input.setMotionSensors(false);
        if (m_Installed)
        {
            fixes::setWeaponEvents(nullptr);
        }
    }

    bool Controls::install(HookGroup& hooks, ui::FrontEndUpdate& frontEnd)
    {
        m_Installed = true;
        m_Input.setControllerFilter(&m_Ports);
        fixes::setWeaponEvents(this);
        const bool pointing = m_Pointer.install(frontEnd);
        const bool typing = m_ProfileKeyboard.install(frontEnd);
        return m_Camera.install(hooks) && pointing && typing;
    }

    void Controls::zoom(fixes::layout::WeaponInstance& weapon, float previous, float& next, float frameShare)
    {
        m_Triggers.zoom(weapon, previous, next, frameShare, m_Device.keyboardActive());
    }

    void Controls::shot(const fixes::layout::WeaponInstance& weapon, float interval)
    {
        m_Triggers.shot(weapon, interval);
    }
}
