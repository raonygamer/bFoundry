#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <cstddef>

// BLACK's camera (USA default.xbe).
namespace black
{
    using foundry::Padding;

    // The camera, as far as its projection goes. The zoom's update takes it in EAX
    // (0x1BB2D6), the camera's update in EBX (0x2034D6).
    struct Camera
    {
        Padding<0x750> Unknown0;
        // The vertical field of view, in degrees, which the zoom's update sets.
        float FieldOfView;
        Padding<0x16A0 - 0x754> Unknown754;
        // The tangent of half the field of view, from which the culling planes are made.
        float CullingTangent;
    };

    static_assert(offsetof(Camera, FieldOfView) == 0x750 && offsetof(Camera, CullingTangent) == 0x16A0);

    // The view the particles are sized for, with the camera's field of view copied in
    // (0x16DF4D, in EAX).
    struct ParticleView
    {
        Padding<0x6C> Unknown0;
        float FieldOfView;
    };

    static_assert(offsetof(ParticleView, FieldOfView) == 0x6C);
}
