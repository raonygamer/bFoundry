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

    /// Drawable area of a RenderWare raster, read at USA 0x2B790.
    struct CameraRaster
    {
        Padding<0xC> Unknown0; ///< Parent raster and pixel storage.
        std::uint32_t Width;   ///< Raster width in title pixels.
        std::uint32_t Height;  ///< Raster height in title pixels.
        Padding<8> Unknown14;  ///< Depth and stride.
        std::int16_t X;        ///< Horizontal sub-raster offset.
        std::int16_t Y;        ///< Vertical sub-raster offset.
    };

    static_assert(offsetof(CameraRaster, Width) == 0xC && offsetof(CameraRaster, X) == 0x1C);

    /// RenderWare frustum plane at USA 0xCF5C9.
    struct CameraPlane
    {
        std::array<float, 4> Equation; ///< XYZ normal and distance.
        Padding<4> Unknown10;          ///< Axis selectors.
    };

    static_assert(sizeof(CameraPlane) == 20);

    /// Renderer object linking the camera to its spatial frame.
    struct RenderCamera
    {
        Padding<0x04> Unknown0;      ///< Unmapped bytes before Frame.
        GPointer<CameraFrame> Frame; ///< Frame whose transform places the view in the scene.
        Padding<0x14 - 8> Unknown8;  ///< RenderWare object header.
        std::uint32_t Mode;          ///< Two selects parallel projection at USA 0x2B935.
        Padding<8> Unknown18;        ///< Begin and end update callbacks.
        /// World to homogeneous viewport coordinates. Divide X and Y by Z for the screen fraction.
        /// @note The world camera stores this at 0x20 and mirrors it at Display::Camera, before drawing the world.
        std::array<CameraAxis, 4> Projection;
        GPointer<const CameraRaster> Raster; ///< Colour raster supplying the logical viewport.
        Padding<4> Unknown64;                ///< Depth raster.
        std::array<float, 2> ViewWindow;     ///< Half extents one unit in front of the camera.
        std::array<float, 2> Reciprocal;     ///< Reciprocal half extents at USA 0x2B8C2.
        std::array<float, 2> Offset;         ///< Off-axis projection shift.
        float NearPlane;                     ///< First visible distance in world units.
        float FarPlane;                      ///< Last visible distance in world units.
        Padding<0x94 - 0x88> Unknown88;      ///< Fog distance and screen depth coefficients.
        std::array<CameraPlane, 6> Planes;   ///< Far, near and four side planes in world space.

        /// RenderWare device callback at USA 0x2B830, invoked by 0x2DA8A with the camera as its second argument.
        FOUNDRY_API static GFunction<std::uint32_t(std::uint32_t, GPointer<const RenderCamera>, std::uint32_t)>::Resolved Begin;
    };

    static_assert(offsetof(RenderCamera, Mode) == 0x14 && offsetof(RenderCamera, Raster) == 0x60 && offsetof(RenderCamera, Reciprocal) == 0x70);
    static_assert(offsetof(RenderCamera, Offset) == 0x78 && offsetof(RenderCamera, Planes) == 0x94);
    static_assert(offsetof(RenderCamera, Projection) == 0x20 && offsetof(RenderCamera, ViewWindow) == 0x68 && offsetof(RenderCamera, NearPlane) == 0x80);

    /// The camera the display draws the world through (Display::Camera).
    struct GameCamera
    {
        Padding<0x50> Unknown0;         ///< Before the effect distance multiplier.
        float DistanceScale;            ///< Multiplies the decal range at USA 0x15AD9D.
        Padding<4> Unknown54;           ///< Before Render.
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

    static_assert(offsetof(GameCamera, DistanceScale) == 0x50 && offsetof(GameCamera, Render) == 0x58 && offsetof(GameCamera, Target) == 0x68);

    /// Display camera data shared by title visibility, projection and drawing.
    /// @note USA 0x16F770 selects a GameCamera in EDX and writes the view at Display + 0xCF00 in EBX.
    struct CameraState
    {
        Padding<0x10> Unknown0;                      ///< Camera header.
        std::array<std::array<float, 4>, 6> Frustum; ///< Two plane equations followed by four transposed side planes.
        std::array<float, 16> WorldToView;           ///< Mirrored eye transform at USA 0x16D8B8.
        std::array<float, 16> ViewToClip;            ///< Projection of eye-space vertices at USA 0x16DE2A.
        std::array<float, 16> WorldToClip;           ///< Base view-projection at USA 0x16F80B.
        std::array<float, 16> ObjectToClip;          ///< Current transform, including any local pose from USA 0x16F690.
        std::array<std::int32_t, 4> Viewport;        ///< X, Y, width and height in title pixels.
        std::array<float, 2> Depth;                  ///< Normalized depth interval.
        Padding<8> Unknown188;                       ///< Alignment before screen projection.
        CameraMatrix Screen;                         ///< World to homogeneous screen fractions.
        std::array<float, 3> Position;               ///< Camera origin in world space.
        Padding<0x1F0 - 0x1DC> Unknown1DC;           ///< Remaining camera state.
        CameraMatrix Object;                         ///< Local pose of the active draw.
        std::uint8_t Identity;                       ///< One for world-space draws.

        /// Publish the camera for simulation and rendering at USA 0x16F770. Plain ret at 0x16F918.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<CameraState>>, InRegister<bjit::guest::Register::EDX, GPointer<const GameCamera>>)>::Resolved Select;
    };

    static_assert(offsetof(CameraState, Frustum) == 0x10 && offsetof(CameraState, WorldToView) == 0x70 && offsetof(CameraState, ViewToClip) == 0xB0);
    static_assert(offsetof(CameraState, WorldToClip) == 0xF0 && offsetof(CameraState, ObjectToClip) == 0x130 && offsetof(CameraState, Viewport) == 0x170);
    static_assert(offsetof(CameraState, Screen) == 0x190 && offsetof(CameraState, Position) == 0x1D0 && offsetof(CameraState, Object) == 0x1F0 && offsetof(CameraState, Identity) == 0x230);

    /// View parameters used to size particles.
    ///
    /// @note The view the particles are sized for, with the camera's field of view copied in (0x16DF4D, in EAX).
    struct ParticleView
    {
        Padding<0x48> Unknown0;         ///< Before the particle lens at USA 0x15B936.
        std::array<float, 2> Window;    ///< Half extents of the screen at unit depth.
        std::array<float, 2> Scale;     ///< Horizontal and vertical projection scales at USA 0x16E14C.
        Padding<0x6C - 0x58> Unknown58; ///< RenderWare links.
        float FieldOfView;              ///< Vertical viewing angle copied from the camera.
        Padding<0x84 - 0x70> Unknown70; ///< Aspect and raster dimensions.
        float Near;                     ///< Minimum particle distance at USA 0x16DF57.
        float Far;                      ///< Maximum particle distance at USA 0x16DFAC.
    };

    static_assert(offsetof(ParticleView, Window) == 0x48 && offsetof(ParticleView, Scale) == 0x50 && offsetof(ParticleView, FieldOfView) == 0x6C);
    static_assert(offsetof(ParticleView, Near) == 0x84 && offsetof(ParticleView, Far) == 0x88);
}
