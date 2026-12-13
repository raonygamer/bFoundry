#include <foundry/input/camera/CameraInput.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/LookController.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/input/camera/LookInput.hpp>
#include <foundry/input/controls/ActiveDevice.hpp>
#include <foundry/input/desktop/DesktopWindow.hpp>
#include <foundry/input/dualsense/AdaptiveTriggers.hpp>
#include <foundry/input/motion/GyroSettings.hpp>
#include <foundry/input/settings/ControllerSettings.hpp>
#include <foundry/input/settings/KeyboardSettings.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Padding.hpp>

#include <array>
#include <chrono>
#include <cstddef>

namespace foundry::input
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

        // The aim's update's stack there.
        struct LatchFrame
        {
            Padding<0x18> Unknown0;
            GPointer<const black::WeaponInstance> Weapon;
        };

        static_assert(offsetof(LatchFrame, Weapon) == 0x18);
        // The aim assist's pull towards a target, and the code past it, where it skips to
        // without one: mov eax, [edi+0xEC].
        constexpr game::CodeSite TargetAssist = { 0x001DCDAB, "8B 87 EC 00 00 00 8B" };
        constexpr game::CodeSite AfterTargetAssist = { 0x001DCE3B, "8B 97 EC 00 00 00 F3" };
        // The aim assist's slowing of the turn near a target, and the code past it:
        // mov edx, [esp+0x18]; mov esi, [ebx+0x8C]; and mov al, [ebx+0x101].
        constexpr game::CodeSite ControllerAssist = { 0x001ECE64, "8B 54 24 18 8B B3" };
        constexpr game::CodeSite AfterControllerAssist = { 0x001ECF48, "8A 83 01 01 00 00 84 C0 8B" };

        std::uint64_t GetNanoseconds()
        {
            return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }
    }

    CameraInput::CameraInput(const Parts& components) noexcept :
        parts(components)
    {
    }

    bool CameraInput::Install(HookGroup& hooks)
    {
        constexpr std::array Sites = { Stick, Turn, Latch, TargetAssist, AfterTargetAssist, ControllerAssist, AfterControllerAssist };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "the camera's input", Sites))
        {
            return false;
        }
        hooks.HookInstruction(Turn.Address, [this](bjit::hook::InstructionContext& context)
        {
            parts.Window.Poll();
            const auto moved = parts.Window.Take();
            auto& look = *bjit::guest::ToPointer<black::LookController>(context.GetRegister(bjit::guest::Register::ESI));
            const CameraTurn turn = parts.Gyro.Take(GetNanoseconds(), look.AimWanted != 0 || look.AimHeld != 0);
            // The free camera flies by the mouse: the view holds still.
            if (parts.Window.IsDiverted())
            {
                return;
            }
            if (!moved && turn.Yaw == 0.f && turn.Pitch == 0.f && !turn.Recenter)
            {
                return;
            }
            const float scale = context.GetXMM(2).F32[0];
            float x = 0.f;
            float y = 0.f;
            if (moved)
            {
                x = moved->first;
                y = moved->second;
                parts.Keyboard.MouseMotion(x, y, look.IsZoomed(scale));
            }
            const auto& timer = *bjit::guest::ToPointer<const black::GameTimer>(context.GetRegister(bjit::guest::Register::EDI));
            input::ApplyTurn(look, x, y, turn, scale * timer.Delta);
        });
        hooks.HookInstruction(Stick.Address, [this](bjit::hook::InstructionContext& context)
        {
            if (parts.Device.IsKeyboardActive())
            {
                return;
            }
            const auto& look = *bjit::guest::ToPointer<const black::LookController>(context.GetRegister(bjit::guest::Register::ESI));
            parts.Controller.Look(context.GetXMM(3).F32[0], context.GetXMM(0).F32[0], look.IsZoomed(context.GetXMM(2).F32[0]));
        });
        hooks.HookInstruction(Latch.Address, [this](bjit::hook::InstructionContext& context)
        {
            auto& look = *bjit::guest::ToPointer<black::LookController>(context.GetRegister(bjit::guest::Register::EBX));
            const GPointer<const black::WeaponInstance> weapon = bjit::guest::ToPointer<const LatchFrame>(context.GetRegister(bjit::guest::Register::ESP))->Weapon;
            const bool supportsZoom = weapon && weapon->Optics && weapon->Optics->Zoom != 1.f;
            const bool keyboard = parts.Device.IsKeyboardActive();
            Aim(look, keyboard, keyboard ? parts.Keyboard.UsesHoldAim() : parts.Controller.UsesHoldAim(), supportsZoom, parts.Triggers.GetAim());
        });
        const auto assisted = [this]
        {
            return !parts.Device.IsKeyboardActive() && parts.Controller.HasAimAssist();
        };
        hooks.HookInstruction(TargetAssist.Address, [assisted](bjit::hook::InstructionContext& context)
        {
            if (!assisted())
            {
                context.ContinueAt(AfterTargetAssist.Address);
            }
        });
        hooks.HookInstruction(ControllerAssist.Address, [assisted](bjit::hook::InstructionContext& context)
        {
            if (!assisted())
            {
                context.ContinueAt(AfterControllerAssist.Address);
            }
        });
        return true;
    }
}
