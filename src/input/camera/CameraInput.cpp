#include <blackout/input/camera/CameraInput.hpp>

#include <blackout/Runner.hpp>
#include <blackout/fixes/WeaponLayout.hpp>
#include <blackout/fixes/WorldLayout.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>
#include <blackout/input/camera/LookController.hpp>
#include <blackout/input/controls/ActiveDevice.hpp>
#include <blackout/input/desktop/DesktopWindow.hpp>
#include <blackout/input/dualsense/AdaptiveTriggers.hpp>
#include <blackout/input/motion/GyroSettings.hpp>
#include <blackout/input/settings/ControllerSettings.hpp>
#include <blackout/input/settings/KeyboardSettings.hpp>

#include <blackout/HookGroup.hpp>

#include <array>
#include <chrono>

namespace blackout::input
{
    namespace
    {
        // The camera's update scales the right stick's turn, the look controller in ESI, the
        // stick's turn across in XMM3 and up in XMM0, and the scale in XMM2: mulss xmm3,
        // xmm2; mulss xmm3, [edi+0x1C].
        constexpr game::CodeSite Stick = { 0x001BD69F, "F3 0F 59 DA F3 0F 59 5F" };
        // It then adds the view's turn to the stick's, the game's timer in EDI: addss xmm3,
        // [esi+0x18]; mulss xmm0, xmm1.
        constexpr game::CodeSite Turn = { 0x001BD6A8, "F3 0F 58 5E 18 F3 0F 59 C1" };
        // The aim's update, once it has toggled AimWanted by the aim button, the look
        // controller in EBX and the weapon in hand at [esp+0x18]: mov al, [esp+0x16];
        // test al, al; jne.
        constexpr game::CodeSite Latch = { 0x001EC903, "8A 44 24 16 84 C0 0F 85 EB" };
        // The aim assist's pull towards a target, and the code past it, where it skips to
        // without one: mov eax, [edi+0xEC].
        constexpr game::CodeSite TargetAssist = { 0x001DCDAB, "8B 87 EC 00 00 00 8B" };
        constexpr game::CodeSite AfterTargetAssist = { 0x001DCE3B, "8B 97 EC 00 00 00 F3" };
        // The aim assist's slowing of the turn near a target, and the code past it:
        // mov edx, [esp+0x18]; mov esi, [ebx+0x8C]; and mov al, [ebx+0x101].
        constexpr game::CodeSite ControllerAssist = { 0x001ECE64, "8B 54 24 18 8B B3" };
        constexpr game::CodeSite AfterControllerAssist = { 0x001ECF48, "8A 83 01 01 00 00 84 C0 8B" };

        std::uint64_t nanoseconds()
        {
            return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }
    }

    CameraInput::CameraInput(const Parts& parts) noexcept :
        m_Parts(parts)
    {
    }

    bool CameraInput::install(HookGroup& hooks)
    {
        constexpr std::array sites = { Stick, Turn, Latch, TargetAssist, AfterTargetAssist, ControllerAssist, AfterControllerAssist };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "the camera's input", sites))
        {
            return false;
        }
        hooks.hookInstruction(Turn.Address, [this](bjit::InstructionContext& context)
        {
            m_Parts.Window.poll();
            const auto moved = m_Parts.Window.take();
            auto& look = *bjit::toPointer<layout::LookController>(context.registerValue(bjit::Register::ESI));
            const CameraTurn turn = m_Parts.Gyro.take(nanoseconds(), look.AimWanted != 0 || look.AimHeld != 0);
            if (!moved && turn.Yaw == 0.f && turn.Pitch == 0.f && !turn.Recenter)
            {
                return;
            }
            const float scale = context.xmm(2).F32[0];
            float x = 0.f;
            float y = 0.f;
            if (moved)
            {
                x = moved->first;
                y = moved->second;
                m_Parts.Keyboard.mouseMotion(x, y, look.zoomed(scale));
            }
            const auto& timer = *bjit::toPointer<const fixes::layout::GameTimer>(context.registerValue(bjit::Register::EDI));
            look.turn(x, y, turn, scale * timer.Delta);
        });
        hooks.hookInstruction(Stick.Address, [this](bjit::InstructionContext& context)
        {
            if (m_Parts.Device.keyboardActive())
            {
                return;
            }
            const auto& look = *bjit::toPointer<const layout::LookController>(context.registerValue(bjit::Register::ESI));
            m_Parts.Controller.look(context.xmm(3).F32[0], context.xmm(0).F32[0], look.zoomed(context.xmm(2).F32[0]));
        });
        hooks.hookInstruction(Latch.Address, [this](bjit::InstructionContext& context)
        {
            auto& look = *bjit::toPointer<layout::LookController>(context.registerValue(bjit::Register::EBX));
            const auto weapon = bjit::load<bjit::Pointer32<const fixes::layout::WeaponInstance>>(context.registerValue(bjit::Register::ESP) + 0x18);
            const bool supportsZoom = weapon && weapon->Optics && weapon->Optics->Zoom != 1.f;
            const bool keyboard = m_Parts.Device.keyboardActive();
            look.aim(keyboard, keyboard ? m_Parts.Keyboard.holdAim() : m_Parts.Controller.holdAim(), supportsZoom, m_Parts.Triggers.aim());
        });
        const auto assisted = [this]
        {
            return !m_Parts.Device.keyboardActive() && m_Parts.Controller.aimAssist();
        };
        hooks.hookInstruction(TargetAssist.Address, [assisted](bjit::InstructionContext& context)
        {
            if (!assisted())
            {
                context.continueAt(AfterTargetAssist.Address);
            }
        });
        hooks.hookInstruction(ControllerAssist.Address, [assisted](bjit::InstructionContext& context)
        {
            if (!assisted())
            {
                context.continueAt(AfterControllerAssist.Address);
            }
        });
        return true;
    }
}
