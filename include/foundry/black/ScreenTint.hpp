#pragma once

#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>

#include <array>

namespace black
{
    /// The two colour layers applied after the viewmodel at USA 0x1EEB44.
    struct ScreenTint
    {
        /// USA 0x16E28F rejects opacity under one percent. 0x16E451 selects the blend.
        struct Layer
        {
            std::array<float, 4> Color;              ///< Tint and opacity.
            std::uint8_t Additive;                   ///< One for additive, zero for source over.
            foundry::Padding<0x30 - 0x11> Unknown11; ///< Interpolation state.
        };

        std::array<Layer, 2> Layers;      ///< Environment then transient tint.
        foundry::Padding<0x20> Unknown60; ///< Animation state.
        std::array<float, 4> Override;    ///< Authored colour and weight at USA 0x16FFED.

        /// USA 0x16FF20 takes display + 0xD300 on the stack and returns with ret 4.
        FOUNDRY_API static GFunction<void(GPointer<ScreenTint>)>::Resolved Draw;
    };

    static_assert(sizeof(ScreenTint::Layer) == 0x30 && offsetof(ScreenTint::Layer, Additive) == 0x10 && offsetof(ScreenTint, Override) == 0x80);
}
