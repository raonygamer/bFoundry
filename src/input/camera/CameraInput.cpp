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
#include <numbers>
#include <optional>
#include <utility>

namespace foundry::input
{
    namespace
    {
        /// Right-stick scaling in BLACK's camera update.
        ///
        /// @note At 0x1BD69F ESI holds the look controller, XMM3 and XMM0 the horizontal and vertical turn and
        ///       XMM2 the scale. The code multiplies XMM3 by XMM2 then by [EDI+0x1C].
        constexpr game::CodeSite Stick = { 0x001BD69F, "F3 0F 59 DA F3 0F 59 5F" };
        /// Combines stick and accumulated camera turns.
        ///
        /// @note At 0x1BD6A8 EDI holds the game timer at `addss xmm3, [esi+0x18]` followed by `mulss xmm0, xmm1`.
        constexpr game::CodeSite TurnSite = { 0x001BD6A8, "F3 0F 58 5E 18 F3 0F 59 C1" };
        /// Aim update after BLACK toggles AimWanted.
        ///
        /// @note At 0x1EC903 EBX holds the look controller and [ESP+0x18] the held item. The code loads AL from
        ///       [ESP+0x16], tests it and branches on nonzero.
        constexpr game::CodeSite Latch = { 0x001EC903, "8A 44 24 16 84 C0 0F 85 EB" };

        /// Stack contents at the aim latch instruction.
        struct LatchFrame
        {
            Padding<0x18> Unknown0;                       ///< Locals preceding the guest instance pointer.
            GPointer<const black::WeaponInstance> Weapon; ///< Instance whose optics determine whether zoom is available.
        };

        static_assert(offsetof(LatchFrame, Weapon) == 0x18);
        /// Start of the game's target attraction.
        ///
        /// @note The sequence begins with `mov eax, [edi+0xEC]` at 0x1DCDAB.
        constexpr game::CodeSite TargetAssist = { 0x001DCDAB, "8B 87 EC 00 00 00 8B" };
        /// Continuation used by BLACK when there is no target.
        ///
        /// @note The load at 0x1DCE3B resumes with EDX from [EDI+0xEC].
        constexpr game::CodeSite AfterTargetAssist = { 0x001DCE3B, "8B 97 EC 00 00 00 F3" };
        /// Start of the turn slowdown near a target.
        ///
        /// @note At 0x1ECE64 BLACK loads EDX from [ESP+0x18] then ESI from [EBX+0x8C].
        constexpr game::CodeSite ControllerAssist = { 0x001ECE64, "8B 54 24 18 8B B3" };
        /// Continuation past the slowdown.
        ///
        /// @note The next test starts with `mov al, [ebx+0x101]` at 0x1ECF48.
        constexpr game::CodeSite AfterControllerAssist = { 0x001ECF48, "8A 83 01 01 00 00 84 C0 8B" };

        /// Requested tilt in radians, consumed by the camera update.
        ///
        /// @note Kept out of CameraInput, whose size fixes the offsets inline accessors use in built mods.
        std::optional<float> RequestedPitch;
        float RequestedTurn = 0.f; ///< Change of heading in radians, consumed by the camera update.
        float SpinRate = 0.f;      ///< Steady change of heading in radians per second of game time.

        constexpr float DegreesPerRadian = 180.f / std::numbers::pi_v<float>; ///< Scale of the look controller's angles.

        /// Samples the gyro integration clock.
        ///
        /// @return Nanoseconds since the monotonic clock's epoch.
        std::uint64_t GetNanoseconds()
        {
            return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }
    }

    void CameraInput::SetPitch(float radians) noexcept
    {
        RequestedPitch = radians;
    }

    void CameraInput::Turn(float radians) noexcept
    {
        RequestedTurn += radians;
    }

    void CameraInput::Spin(float radiansPerSecond) noexcept
    {
        SpinRate = radiansPerSecond;
    }

    CameraInput::CameraInput(const Parts& components) noexcept :
        parts(components)
    {
    }

    bool CameraInput::Install(HookGroup& hooks)
    {
        constexpr std::array Sites = { Stick, TurnSite, Latch, TargetAssist, AfterTargetAssist, ControllerAssist, AfterControllerAssist };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "the camera's input", Sites))
        {
            return false;
        }
        hooks.HookInstruction(TurnSite.Address, [this](bjit::hook::InstructionContext& context)
        {
            parts.Window.Poll();
            const auto moved = parts.Window.Take();
            auto& look = *bjit::guest::ToPointer<black::LookController>(context.GetRegister(bjit::guest::Register::ESI));
            const CameraTurn turn = parts.Gyro.Take(GetNanoseconds(), look.AimWanted != 0 || look.AimHeld != 0);
            if (const auto requested = std::exchange(RequestedPitch, std::nullopt))
            {
                // The controller's tilt grows downward.
                look.Pitch = -*requested * DegreesPerRadian;
            }
            const auto& timer = *bjit::guest::ToPointer<const black::GameTimer>(context.GetRegister(bjit::guest::Register::EDI));
            look.Yaw += (std::exchange(RequestedTurn, 0.f) + SpinRate * timer.Delta) * DegreesPerRadian;
            // The free camera flies by the mouse: the view holds still.
            if (parts.Window.IsMenu() || parts.Window.IsDiverted())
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
