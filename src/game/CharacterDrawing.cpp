#include <foundry/game/CharacterDrawing.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runtime.hpp>

#include <utility>

namespace foundry::game
{
    namespace
    {
        /// Only pointer slots are borrowed. BLACK keeps palette and attachment data after submission.
        struct DrawScope
        {
            black::Character& Body;                         ///< Owner of the attachment slots.
            black::AnimationPalette& Skin;                  ///< Active skin, including a mod-provided palette.
            GPointer<black::MuzzleTransform> Transforms;    ///< Prior skin buffer.
            GPointer<black::CharacterAttachments> Primary;  ///< Prior weapon model.
            decltype(black::Character::Accessories) Extras; ///< Prior accessory slots.

            /// Restore before any outer hook sees the result, even on a failed title call.
            ~DrawScope()
            {
                Skin.Current = Transforms;
                Body.Attachments = Primary;
                Body.Accessories = Extras;
            }
        };
    }

    void ObserveCharacters(HookGroup& hooks)
    {
        if (!black::Character::Submit)
            return;
        // USA 0x1C61B7 copies Current into the render queue, 0x1C61F4 processes
        // accessories and 0x1C6211 reads the weapon. Keep all three coherent.
        hooks.HookFunction(black::Character::Submit, [](auto& original, GPointer<black::Character> body, std::uint32_t flags)
        {
            if (!body || !body->Rig || !body->Rig->Palette || !body->Rig->Palette->Current)
                return original(body, flags);
            auto& skin = *body->Rig->Palette;
            CharacterDrawing draw;
            draw.Subject = body;
            draw.Transforms = skin.Current;
            draw.Primary = body->Attachments;
            draw.Accessories = body->Accessories;
            GetRuntime().GetEvents().Publish(draw);
            if (!draw.Transforms || (draw.Transforms == skin.Current && draw.Primary == body->Attachments && draw.Accessories == body->Accessories))
                return original(body, flags);
            DrawScope scope{
                *body, skin, std::exchange(skin.Current, draw.Transforms),
                std::exchange(body->Attachments, draw.Primary), std::exchange(body->Accessories, draw.Accessories)
            };
            original(body, flags);
        });
    }
}
