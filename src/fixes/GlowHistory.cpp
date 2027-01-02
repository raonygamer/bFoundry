#include <foundry/fixes/GlowHistory.hpp>

#include <foundry/GPointer.hpp>
#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/SceneEffects.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/host/d3d/Direct3D.hpp>

namespace foundry::fixes
{
    /// Draw order and weights of BLACK's persistent glow surface.
    namespace
    {
        /// The previous image's weight has just been pushed and EBX still holds the scene effects.
        ///
        /// @note USA 0x178C82 loads EBX from the argument passed at 0x1EEAFB. The call at
        ///       0x178CDB preserves it until this LEA. Of the three blends in that routine,
        ///       only 0x177C42 updates the persistent image. At 0x171A24 the helper takes
        ///       current RGB from XMM0 and destination weight from the last stack argument.
        constexpr game::CodeSite Blend = { 0x00177C31, "8D 9E A8 00 00 00 50 51 8D 96 B8 00 00 00 52 8B FE E8 ? ? ? ?" };

        /// Per-hook state used only by the title thread submitting the scene.
        class GlowHistory
        {
        public:
            /// Discards the previous silhouette for exactly the first frame of either draw order.
            ///
            /// @param context State at Blend, before the other arguments are pushed.
            void operator()(bjit::hook::InstructionContext& context) const
            {
                using bjit::guest::Register;
                const GPointer<const black::SceneEffects> effects(context.GetRegister(Register::EBX));
                const bool deferred = effects->IsViewmodelDeferred();
                if (deferred == wasDeferred)
                    return;
                wasDeferred = deferred;
                // A reload leaves bright sky in history where the hand now covers it.
                // Replace both weights together to preserve the brightness of the sky.
                context.GetXMM(0).F32[0] = 1.f;
                *GPointer<float>(context.GetRegister(Register::ESP)) = 0.f;
            }

        private:
            mutable bool wasDeferred = false; ///< Whether the previous glow image excluded the viewmodel.
        };
    }

    void ResetGlowOnViewmodelChange(HookGroup& hooks)
    {
        constexpr game::CodeSite Sites[] = {
            { 0x001EE955, "83 B8 D4 30 08 00 01 74 2A 8A 88 B9 E2 04 00" },
            { 0x001EEAFB, "56 E8 ? ? ? ? A1 ? ? ? ? 39 B8 D4 30 08 00 75 29" },
            { 0x00178C80, "51 53 8B 5C 24 0C 56 57 8D 83 A0 3E 05 00" },
            { 0x00177C24, "F3 0F 10 05 ? ? ? ? 68 CD CC CC 3E" },
            Blend,
        };
        if (const auto* device = GetHost().Direct3D; device && !device->GetFrameSurface() && game::Present(game::CodeSearch(*GetRunner().Machine), "viewmodel glow", Sites))
            hooks.HookInstruction(Blend.Address, GlowHistory{});
    }
}
