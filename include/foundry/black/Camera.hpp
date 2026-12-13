#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// BLACK's camera (USA default.xbe).
namespace black
{
    using foundry::Padding;

    // A view the game's camera can look through, which the camera names as its target.
    struct CameraView
    {
        Padding<0x10> Unknown0;
    };

    // The camera the player looks through: its view and its projection. The zoom's update
    // takes it in EAX (0x1BB2D6, which reads Active at 0x1BB2BF), the camera's update in EBX
    // (0x2034D6).
    struct Camera
    {
        Padding<0x740> Unknown0;
        // The view the display's camera looks through while it is this camera's.
        CameraView View;
        // The vertical field of view, in degrees, which the zoom's update sets.
        float FieldOfView;
        Padding<0x16A0 - 0x754> Unknown754;
        // The tangent of half the field of view, from which the culling planes are made.
        float CullingTangent;
        // Set while it is in use.
        std::uint8_t Active;

        FOUNDRY_API static GPointer<GPointer<Camera>>::Resolved Current;

        static Camera* Get() noexcept
        {
            return Current->Get();
        }
    };

    static_assert(offsetof(Camera, View) == 0x740 && offsetof(Camera, FieldOfView) == 0x750 && offsetof(Camera, CullingTangent) == 0x16A0 && offsetof(Camera, Active) == 0x16A4);

    // One of a matrix's rows: an axis, or the position, and a word the game keeps with it.
    struct CameraAxis
    {
        std::array<float, 3> Direction;
        std::uint32_t Flags;
    };

    struct CameraMatrix
    {
        CameraAxis Right;
        CameraAxis Up;
        CameraAxis Forward;
        CameraAxis Position;
    };

    static_assert(sizeof(CameraMatrix) == 0x40);

    // Where a camera is: in its parent's space, and in the world's.
    struct CameraFrame
    {
        Padding<0x10> Unknown0;
        CameraMatrix Local;
        CameraMatrix World;
    };

    static_assert(offsetof(CameraFrame, Local) == 0x10 && offsetof(CameraFrame, World) == 0x50);

    struct RenderCamera
    {
        Padding<0x04> Unknown0;
        GPointer<CameraFrame> Frame;
    };

    // The camera the display draws the world through (Display::Camera).
    struct GameCamera
    {
        Padding<0x58> Unknown0;
        GPointer<RenderCamera> Render;
        Padding<0x68 - 0x5C> Unknown5C;
        // The view it looks through: the player's camera's while the player plays.
        GPointer<const CameraView> Target;

        // Moves the camera in EDI to its target's view, once a frame (0xD2F40). Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<GameCamera>>)>::Resolved Update;

        // Its frame, where it has one.
        CameraFrame* GetFrame() const noexcept
        {
            return Render && Render->Frame ? Render->Frame.Get() : nullptr;
        }
    };

    static_assert(offsetof(GameCamera, Render) == 0x58 && offsetof(GameCamera, Target) == 0x68);

    // The view the particles are sized for, with the camera's field of view copied in
    // (0x16DF4D, in EAX).
    struct ParticleView
    {
        Padding<0x6C> Unknown0;
        float FieldOfView;
    };

    static_assert(offsetof(ParticleView, FieldOfView) == 0x6C);
}
