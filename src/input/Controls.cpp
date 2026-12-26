#include <foundry/input/Controls.hpp>

#include <foundry/settings/Settings.hpp>

#include <foundry/host/Input.hpp>

namespace foundry::input
{
    Controls::Controls(foundry::host::Input& hostInput, Settings& settings) :
        input(hostInput),
        keys(hostInput, device),
        keyboardSettings(settings),
        controllerSettings(settings),
        mapping(keys, keyboardSettings, settings),
        pad(keys, mapping),
        window(hostInput, device, keys, pad),
        triggerSettings(settings),
        triggers(hostInput, triggerSettings),
        gyro(settings),
        bindings(
            settings,
            [this]
    {
        return ports.GetPressed();
    },
            [this]
    {
        return keys.Held(keys::Escape);
    }
        ),
        ports(hostInput, { device, bindings, triggers, controllerSettings, pad, window, gyro }),
        artwork(ports, bindings),
        camera({ device, window, gyro, triggers, keyboardSettings, controllerSettings }),
        pointer(window, pad)
    {
    }

    Controls::~Controls()
    {
        input.SetControllerFilter(nullptr);
        input.SetMotionSensors(false);
        if (installed)
        {
            fixes::SetWeaponEvents(nullptr);
        }
    }

    bool Controls::Install(HookGroup& hooks, ui::FrontEndUpdate& frontEnd)
    {
        installed = true;
        input.SetControllerFilter(&ports);
        fixes::SetWeaponEvents(this);
        const bool pointing = pointer.Install(frontEnd);
        return camera.Install(hooks) && pointing;
    }

    void Controls::Zoom(black::WeaponInstance& weapon, float previous, float& next, float frameShare)
    {
        triggers.Zoom(weapon, previous, next, frameShare, device.IsKeyboardActive());
    }

    void Controls::Shot(const black::WeaponInstance& weapon, float interval)
    {
        triggers.Shot(weapon, interval);
    }
}
