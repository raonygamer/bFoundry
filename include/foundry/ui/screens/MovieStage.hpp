#pragma once

#include <foundry/Export.hpp>

#include <foundry/GPointer.hpp>
#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/scene/Node.hpp>
#include <foundry/ui/scene/blueprints/RulerBlueprint.hpp>

#include <bjit/guest/Memory.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace black
{
    struct FrontEnd;
}

namespace foundry::ui::scene
{
    class NodeTree;
}

/// Native replacements for the front end's movies, sharing stage geometry, timing, colours, text and texture
/// lookups.
namespace foundry::ui::screens
{
    /// Reference canvas for screens replacing the front end's 640 by 480 movies.
    inline constexpr scene::Point Stage = { 640.f, 480.f };
    inline constexpr float FrameSeconds = 1.f / 30.f; ///< Seconds per frame for animation keys authored at 30 Hz.

    /// Intensity multiplier for drawing through the game's gamma ramp.
    ///
    /// @note Apt submits the movies' RGB at half intensity before BLACK's ramp restores it.
    inline constexpr scene::Colour Shaded = { 0.5f, 0.5f, 0.5f, 1.f };

    /// Converts a movie colour to the canvas's pre-ramp intensity.
    ///
    /// @param argb Packed alpha, red, green and blue from most to least significant byte.
    /// @return Normalized RGBA with halved RGB and unchanged alpha.
    constexpr scene::Colour ShadedFromARGB(std::uint32_t argb) noexcept
    {
        return scene::Tinted(scene::RGBA(argb >> 16 & 0xFF, argb >> 8 & 0xFF, argb & 0xFF, argb >> 24), Shaded);
    }

    /// Text origin relative to the field's top-left corner.
    ///
    /// @note Apt places text two units right and six down at 0x118764. Movie bounds begin two above and left of
    ///       the field origin.
    inline constexpr scene::Point FieldInset = { 2.f, 6.f };

    /// Converts a movie's placement to layout alignment.
    ///
    /// @param corner Top-left position in parent units.
    /// @param size Size of the box.
    /// @param parent Parent size, differing from the box size on each axis.
    /// @return Fraction of the spare extent on each axis.
    constexpr scene::Point Alignment(scene::Point corner, scene::Point size, scene::Point parent) noexcept
    {
        return { corner.X / (parent.X - size.X), corner.Y / (parent.Y - size.Y) };
    }

    /// Tests whether releasing a page should play its closing animation.
    ///
    /// @note BLACK reads Main's frame on Release and at 0x1245AB drops the page immediately if it is more than
    ///       ten frames short of the end.
    /// @param frame Zero-based fractional timeline position.
    /// @param frames Number of frames including the closing.
    /// @return True if Main is within ten frames of its last frame.
    inline bool PlaysOut(float frame, std::uint32_t frames) noexcept
    {
        return std::floor(frame) + 1.f + 10.f >= static_cast<float>(frames);
    }

    /// Samples a movie timeline without blending.
    ///
    /// @tparam Key Record with a Frame member.
    /// @tparam Extent Span extent.
    /// @param keys Nonempty sequence ordered by frame.
    /// @param frame Frame to display.
    /// @return The last key at or before the frame, or the first key for earlier frames, borrowed from the span.
    template <typename Key, std::size_t Extent>
    const Key& HeldKey(std::span<const Key, Extent> keys, std::uint32_t frame) noexcept
    {
        const Key* held = &keys.front();
        for (const Key& next : keys)
        {
            if (next.Frame > frame)
            {
                break;
            }
            held = &next;
        }
        return *held;
    }

    /// Sets each native parameter to the string zero as the movies' TriggerGamecode does.
    ///
    /// @param frontEnd Owner of the guest parameter buffers.
    /// @return Borrowed first parameter, or null without writes while a page script call is pending.
    FOUNDRY_API GPointer<const char> NativeParameters(black::FrontEnd& frontEnd);

    /// Creates a ruler in the front end's half-intensity palette.
    ///
    /// @param type Movie design to use.
    /// @return Blueprint tinted from ARGB 0xFFB7C2B0.
    FOUNDRY_API scene::RulerBlueprint Ruler(scene::RulerType type);

    /// Appends a fixed-size child.
    ///
    /// @param tree Destination tree.
    /// @param parent Live node receiving the child.
    /// @param name Local name to copy.
    /// @param size Width and height in parent units.
    /// @return New child handle.
    FOUNDRY_API scene::NodeID Box(scene::NodeTree& tree, scene::NodeID parent, std::string_view name, scene::Point size);

    /// Places a fixed-size child by its alignment on the movie stage.
    ///
    /// @param tree Destination tree.
    /// @param parent Live node receiving the child.
    /// @param name Local name to copy.
    /// @param corner Top-left placement in parent units.
    /// @param size Width and height of the child.
    /// @param parentSize Reference extent, differing from the child on both axes.
    /// @return New child handle.
    FOUNDRY_API scene::NodeID Placed(scene::NodeTree& tree, scene::NodeID parent, std::string_view name, scene::Point corner, scene::Point size, scene::Point parentSize = Stage);

    /// Keeps a Text component synchronized with the game's language and active device.
    ///
    /// @note As with the movies' dollar-prefixed names, query every frame. The game's text lookup and
    ///       i18n::GameText keep the same guest address while a string is unchanged.
    class FOUNDRY_API GameStringText
    {
    public:
        /// Leaves the binding unconfigured for later assignment.
        GameStringText() = default;
        /// Binds a text node to a named game string.
        ///
        /// @param textNode Live node with a Text component.
        /// @param name Name hashed for the string table.
        GameStringText(scene::NodeID textNode, std::string_view name) noexcept;
        /// Binds a text node directly when the original name is unknown.
        ///
        /// @param textNode Live node with a Text component.
        /// @param stringID Game string table identifier.
        GameStringText(scene::NodeID textNode, std::uint32_t stringID) noexcept;

        /// Converts a menu label to its key, omitting an optional leading dollar sign.
        ///
        /// @param name Name from the menu definition.
        /// @return ID in the main string table.
        static std::uint32_t GetID(std::string_view name) noexcept;

        /// Reads a game string on the title thread, including replacements.
        ///
        /// @param stringID Hash of the game string name.
        /// @return Borrowed text or null when unavailable.
        static GPointer<const char> Lookup(std::uint32_t stringID);

        /// Copies at most 256 bytes on a changed lookup, clearing the label for a missing string and leaving it
        /// alone if lookup services are unavailable.
        ///
        /// @param tree Tree containing the live bound node.
        void Refresh(scene::NodeTree& tree);

    private:
        scene::NodeID node;             ///< Destination for the localized text.
        std::uint32_t id = 0;           ///< Hash or direct key used in the string table.
        bjit::guest::Address shown = 0; ///< Guest address used to detect a changed result.
        bool read = false;              ///< Whether even a null result has already been applied.
    };

    /// Finds a texture belonging to a loaded front end movie.
    ///
    /// @param movie Exact name in title memory, including any widescreen suffix.
    /// @param page Zero-based texture index.
    /// @return Borrowed guest address of the Direct3D header, or zero for an unavailable lookup, missing movie or
    ///         invalid page.
    FOUNDRY_API bjit::guest::Address TexturePage(GPointer<const char> movie, std::uint32_t page);
    /// Looks up a movie by a host name such as common.
    ///
    /// @param movie Name copied into the game's heap on first use and retained for future lookups.
    /// @param page Zero-based texture index.
    /// @return Guest address of the Direct3D header, or zero on allocation or lookup failure or an invalid page.
    /// @note Use only on the title's thread.
    FOUNDRY_API bjit::guest::Address TexturePage(std::string_view movie, std::uint32_t page);
}
