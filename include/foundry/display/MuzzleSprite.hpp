#pragma once

#include <foundry/black/Weapon.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/graphics/Scene.hpp>

namespace foundry::display
{
    /// Record the first-person flash after camera blur. The title owns the firing schedule.
    /// @param recorder Active scene recorder.
    /// @param images Shared sprite residency.
    /// @param flash Current stage and selected weapon profile.
    /// @param player Owner of the animated muzzle socket.
    /// @param view Scene projection.
    /// @param draw Packaged muzzle and sprite shaders.
    /// @return Whether a visible stage was submitted.
    FOUNDRY_API bool RecordMuzzleFlash(host::render::Renderer& recorder, MaterialImages& images, const black::MuzzleFlash& flash, const black::Character& player, const graphics::View& view, const host::render::DrawCall& draw);
}
