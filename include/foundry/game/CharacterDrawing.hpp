#pragma once

#include <foundry/Export.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/Muzzle.hpp>
#include <foundry/events/Event.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::game
{
    /// The final model-space pose and attached models going to one character submission.
    ///
    /// @note Runs on the thread issuing the title draw. Earlier handlers may already have
    ///       substituted another palette or set of models. Do not modify the source data.
    ///       A replacement must have the same layout and remain in guest memory until the
    ///       queued draws have been consumed. The runtime restores the simulation pointers.
    struct CharacterDrawing final : events::EventOf<CharacterDrawing>
    {
        static constexpr std::string_view Name = "foundry.game.character.drawing"; ///< SDK event name.

        GPointer<const black::Character> Subject;            ///< Borrowed character for this submission.
        GPointer<black::MuzzleTransform> Transforms;         ///< Current model-space joint frames.
        GPointer<black::CharacterAttachments> Primary;       ///< Equipped model, when drawn.
        decltype(black::Character::Accessories) Accessories; ///< Model slots in title order.
    };

    /// Install the inner draw scope before mods install character or attachment hooks.
    /// @param hooks Runtime hooks removed after the mods have stopped.
    FOUNDRY_API void ObserveCharacters(HookGroup& hooks);
}
