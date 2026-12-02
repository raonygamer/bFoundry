#include "CameraInput.hpp"
#include "LookController.hpp"
#include "core/retail/GameTimer.hpp"
#include "input/dualsense/AdaptiveTriggers.hpp"
#include "input/motion/GyroSettings.hpp"
#include "input/settings/ControllerSettings.hpp"
#include "input/settings/KeyboardSettings.hpp"
#include <blackout/Context.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/RelativePointer.hpp>
#include <blackout/RetailWeaponInstance.hpp>
#include <blackout/ServiceRef.hpp>
#include <chrono>
#include <optional>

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

        struct CameraSites
        {
            static constexpr unsigned Stick = 0x1BD69F, Turn = 0x1BD6A8, Latch = 0x1EC903;
            static constexpr unsigned TargetAssist = 0x1DCDAB, AfterTargetAssist = 0x1DCE3B;
            static constexpr unsigned ControllerAssist = 0x1ECE64, AfterControllerAssist = 0x1ECF48;
        };

        std::optional<blackout::ServiceRef<blackout::PointerInput>> s_Pointer;
        std::optional<blackout::ServiceRef<blackout::RelativePointer>> s_Relative;
        blackout::GuestFunction s_Mouse{}, s_Stick{}, s_Latch{};
        blackout::GuestFunction s_TargetAssist{}, s_AfterTargetAssist{}, s_ControllerAssist{}, s_AfterControllerAssist{};

        void applyMotion(X86Context& cpu)
        {
            const bool blocked = (*s_Relative)->blocked();
            std::int32_t dx{}, dy{};
            const bool moved = (*s_Relative)->take(dx, dy);
            const auto now = std::chrono::steady_clock::now().time_since_epoch();
            const blackout::GPointer<LookController> look(cpu.esi);
            const auto turn = GyroSettings::take(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count(), look->AimWanted || look->AimHeld);
            if (blocked || (!moved && !turn.Yaw && !turn.Pitch && !turn.Recenter) || (*s_Relative)->blocked())
                return;

            const float scale = cpu.xmm[2].f[0];
            float x{}, y{};
            if (moved)
            {
                x = static_cast<float>(dx);
                y = static_cast<float>(dy);
                KeyboardSettings::mouseMotion(x, y, look->zoomed(scale));
            }
            look->turn(x, y, turn, scale * blackout::GPointer<retail::GameTimer>(cpu.edi)->Delta);
        }

        void mouseLook(X86Context* cpu, std::uint8_t* base)
        {
            applyMotion(*cpu);
            s_Mouse(cpu, base);
        }

        void stickLook(X86Context* cpu, std::uint8_t* base)
        {
            if (!(*s_Pointer)->keyboardActive())
                ControllerSettings::look(cpu->xmm[3].f[0], cpu->xmm[0].f[0], blackout::GPointer<LookController>(cpu->esi)->zoomed(cpu->xmm[2].f[0]));
            s_Stick(cpu, base);
        }

        void holdAim(X86Context* cpu, std::uint8_t* base)
        {
            const auto weapon = blackout::GPointer<HoldAimFrame>(cpu->esp)->Weapon;
            const bool supportsZoom = weapon && weapon->Optics && weapon->Optics->Zoom != 1.f;
            const bool keyboard = (*s_Pointer)->keyboardActive();
            blackout::GPointer<LookController>(cpu->ebx)->aim(keyboard, keyboard ? KeyboardSettings::holdAim() : ControllerSettings::holdAim(), supportsZoom, AdaptiveTriggers::aim());
            s_Latch(cpu, base);
        }

        bool aimAssist()
        {
            return !(*s_Pointer)->keyboardActive() && ControllerSettings::aimAssist();
        }

        void targetAssist(X86Context* cpu, std::uint8_t* base)
        {
            (aimAssist() ? s_TargetAssist : s_AfterTargetAssist)(cpu, base);
        }

        void controllerAssist(X86Context* cpu, std::uint8_t* base)
        {
            (aimAssist() ? s_ControllerAssist : s_AfterControllerAssist)(cpu, base);
        }
    }

    bool CameraInput::start(const blackout::ModAPI& api)
    {
        if (!s_Pointer.emplace(api, blackout::PointerInputService))
            return false;
        s_AfterTargetAssist = api.resolveFunction(CameraSites::AfterTargetAssist);
        s_AfterControllerAssist = api.resolveFunction(CameraSites::AfterControllerAssist);
        return s_AfterTargetAssist && s_AfterControllerAssist &&
               (!s_Relative.emplace(api, blackout::RelativePointerService) || api.registerHook(CameraSites::Turn, mouseLook, &s_Mouse)) &&
               api.registerHook(CameraSites::Stick, stickLook, &s_Stick) &&
               api.registerHook(CameraSites::Latch, holdAim, &s_Latch) &&
               api.registerHook(CameraSites::TargetAssist, targetAssist, &s_TargetAssist) &&
               api.registerHook(CameraSites::ControllerAssist, controllerAssist, &s_ControllerAssist);
    }

    void CameraInput::stop()
    {
        s_Relative.reset();
        s_Pointer.reset();
    }
}
