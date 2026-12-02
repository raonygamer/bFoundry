#include "CameraInput.hpp"
#include "LookController.hpp"
#include "core/retail/GameTimer.hpp"
#include "input/dualsense/AdaptiveTriggers.hpp"
#include "input/motion/GyroSettings.hpp"
#include "input/settings/ControllerSettings.hpp"
#include "input/settings/KeyboardSettings.hpp"
#include <blackout/Context.hpp>
#include <blackout/GuestProbe.hpp>
#include <blackout/RetailWeaponInstance.hpp>
#include <blackout/ServiceRef.hpp>
#include <chrono>

namespace input
{
    namespace
    {
        struct HoldAimFrame
        {
            blackout::Padding<0x18> Locals;
            blackout::GPointer<retail::WeaponInstance> Weapon;
        };

        static_assert(offsetof(HoldAimFrame, Weapon) == 0x18);
    }

    const blackout::PointerInput* CameraInput::s_Pointer{};
    const blackout::RelativePointer* CameraInput::s_Relative{};

    bool CameraInput::mouseLook(X86Context& cpu)
    {
        const bool blocked = s_Relative->blocked();
        std::int32_t dx{}, dy{};
        const bool moved = s_Relative->take(dx, dy);
        const auto now = std::chrono::steady_clock::now().time_since_epoch();
        const blackout::GPointer<LookController> look(cpu.esi);
        const auto turn = GyroSettings::take(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count(), look->AimWanted || look->AimHeld);
        if (blocked || (!moved && !turn.Yaw && !turn.Pitch && !turn.Recenter) || s_Relative->blocked())
            return true;

        const float scale = cpu.xmm[2].f[0];
        float x{}, y{};
        if (moved)
        {
            x = static_cast<float>(dx);
            y = static_cast<float>(dy);
            KeyboardSettings::mouseMotion(x, y, look->zoomed(scale));
        }
        look->turn(x, y, turn, scale * blackout::GPointer<retail::GameTimer>(cpu.edi)->Delta);
        return true;
    }

    bool CameraInput::stickLook(X86Context& cpu)
    {
        if (!s_Pointer->keyboardActive())
            ControllerSettings::look(cpu.xmm[3].f[0], cpu.xmm[0].f[0], blackout::GPointer<LookController>(cpu.esi)->zoomed(cpu.xmm[2].f[0]));
        return true;
    }

    bool CameraInput::holdAim(X86Context& cpu)
    {
        const auto weapon = blackout::GPointer<HoldAimFrame>(cpu.esp)->Weapon;
        const bool supportsZoom = weapon && weapon->Optics && weapon->Optics->Zoom != 1.f;
        const bool keyboard = s_Pointer->keyboardActive();
        blackout::GPointer<LookController>(cpu.ebx)->aim(keyboard, keyboard ? KeyboardSettings::holdAim() : ControllerSettings::holdAim(), supportsZoom, AdaptiveTriggers::aim());
        return true;
    }

    bool CameraInput::aimAssist(X86Context&)
    {
        return !s_Pointer->keyboardActive() && ControllerSettings::aimAssist();
    }

    bool CameraInput::start(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::PointerInput> pointer(api, blackout::PointerInputService);
        if (!pointer)
            return false;
        s_Pointer = &*pointer;
        blackout::ServiceRef<blackout::RelativePointer> relative(api, blackout::RelativePointerService);
        s_Relative = relative ? &*relative : nullptr;
        static constexpr blackout::GuestProbe s_Mouse{ mouseLook }, s_Stick{ stickLook }, s_Hold{ holdAim }, s_Assist{ aimAssist };
        return (!s_Relative || s_Mouse.publish(api, "MouseLook")) && s_Stick.publish(api, "StickLook") && s_Hold.publish(api, "HoldAim") && s_Assist.publish(api, "AimAssist");
    }
}
