#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's camera (USA default.xbe).

namespace black
{
    using foundry::Padding;

    /// A view the game's camera can look through, which the camera names as its target.
    struct CameraView
    {
        Padding<0x10> Unknown0; ///< Unmapped bytes to the end of CameraView.
    };

    /// The camera the player looks through: its view and its projection.
    ///
    /// @note The zoom's update takes it in EAX (0x1BB2D6, which reads Active at 0x1BB2BF), the camera's update in
    ///       EBX (0x2034D6).
    struct Camera
    {
        Padding<0x740> Unknown0; ///< Unmapped bytes before View.
        /// The view the display's camera looks through while it is this camera's.
        CameraView View;
        /// The vertical field of view, in degrees, which the zoom's update sets.
        float FieldOfView;
        Padding<0x760 - 0x754> Unknown754; ///< Unmapped bytes before Orientation.
        /// Eye rotation, as a unit quaternion in XYZW order.
        ///
        /// @note USA 0x2034BF and 0xD2F56 pass this same rotation to 0x135C0, which expands it to
        ///       the axes for the world and for the display's projected view, respectively.
        std::array<float, 4> Orientation;
        /// Where the eye is, and a fourth word kept with it.
        ///
        /// @note The character's detail selection measures its distance from here (0x1C5617).
        std::array<float, 4> Position;
        Padding<0x821 - 0x780> Unknown780;  ///< Unmapped bytes before ResetTrails.
        std::uint8_t ResetTrails;           ///< Reproject trails while frozen at USA 0x16D92A.
        Padding<0x16A0 - 0x822> Unknown822; ///< Unmapped bytes before CullingTangent.
        /// The tangent of half the field of view, from which the culling planes are made.
        float CullingTangent;
        /// Set while it is in use.
        std::uint8_t Active;

        FOUNDRY_API static GPointer<GPointer<Camera>>::Resolved Current; ///< Guest cell holding the player's camera.

        /// Reads the resolved camera cell.
        ///
        /// @return The borrowed player camera, or null while absent.
        static Camera* Get() noexcept
        {
            return Current->Get();
        }
    };

    static_assert(offsetof(Camera, View) == 0x740 && offsetof(Camera, FieldOfView) == 0x750 && offsetof(Camera, Orientation) == 0x760);
    static_assert(offsetof(Camera, Position) == 0x770 && offsetof(Camera, ResetTrails) == 0x821 && offsetof(Camera, CullingTangent) == 0x16A0 && offsetof(Camera, Active) == 0x16A4);

    /// One of a matrix's rows: an axis, or the position, and a word the game keeps with it.
    struct CameraAxis
    {
        std::array<float, 3> Direction; ///< Three components of the basis vector or translation.
        std::uint32_t Flags;            ///< Fourth word retained alongside the coordinates.
    };

    /// Camera orientation and translation in four rows.
    struct CameraMatrix
    {
        CameraAxis Right;    ///< Lateral basis vector.
        CameraAxis Up;       ///< Vertical basis vector.
        CameraAxis Forward;  ///< Viewing direction.
        CameraAxis Position; ///< Translation of the camera origin.
    };

    static_assert(sizeof(CameraMatrix) == 0x40);

    /// Where a camera is: in its parent's space, and in the world's.
    struct CameraFrame
    {
        Padding<0x10> Unknown0; ///< Unmapped bytes before Local.
        CameraMatrix Local;     ///< Transform relative to the parent frame.
        CameraMatrix World;     ///< Transform in scene coordinates.
    };

    static_assert(offsetof(CameraFrame, Local) == 0x10 && offsetof(CameraFrame, World) == 0x50);

    /// Renderer object linking the camera to its spatial frame.
    struct RenderCamera
    {
        Padding<0x04> Unknown0;      ///< Unmapped bytes before Frame.
        GPointer<CameraFrame> Frame; ///< Frame whose transform places the view in the scene.
        Padding<0x20 - 8> Unknown8;  ///< Update callbacks and camera mode.
        /// World to homogeneous viewport coordinates. Divide X and Y by Z for the screen fraction.
        /// @note The world camera stores this at 0x20 and mirrors it at Display::Camera, before drawing the world.
        std::array<CameraAxis, 4> Projection;
        Padding<8> Unknown60;            ///< Colour and depth raster references.
        std::array<float, 2> ViewWindow; ///< Half extents one unit in front of the camera.
        Padding<0x80 - 0x70> Unknown70;  ///< Reciprocal view window and offset.
        float NearPlane;                 ///< First visible distance in world units.
        float FarPlane;                  ///< Last visible distance in world units.
    };

    static_assert(offsetof(RenderCamera, Projection) == 0x20 && offsetof(RenderCamera, ViewWindow) == 0x68 && offsetof(RenderCamera, NearPlane) == 0x80);

    /// The camera the display draws the world through (Display::Camera).
    struct GameCamera
    {
        Padding<0x58> Unknown0;         ///< Unmapped bytes before Render.
        GPointer<RenderCamera> Render;  ///< Renderer object supplying the camera transform.
        Padding<0x68 - 0x5C> Unknown5C; ///< Unmapped bytes before Target.
        /// The view it looks through: the player's camera's while the player plays.
        GPointer<const CameraView> Target;

        /// Moves the camera to the target view for this frame.
        ///
        /// @note Moves the camera in EDI to its target's view, once a frame (0xD2F40). Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<GameCamera>>)>::Resolved Update;

        /// Follows the render camera's frame link.
        ///
        /// @return The borrowed frame, or null if either link is missing.
        CameraFrame* GetFrame() const noexcept
        {
            return Render && Render->Frame ? Render->Frame.Get() : nullptr;
        }
    };

    static_assert(offsetof(GameCamera, Render) == 0x58 && offsetof(GameCamera, Target) == 0x68);

    /// View parameters used to size particles.
    ///
    /// @note The view the particles are sized for, with the camera's field of view copied in (0x16DF4D, in EAX).
    struct ParticleView
    {
        Padding<0x6C> Unknown0; ///< Unmapped bytes before FieldOfView.
        float FieldOfView;      ///< Vertical viewing angle copied from the camera.
    };

    static_assert(offsetof(ParticleView, FieldOfView) == 0x6C);
}
