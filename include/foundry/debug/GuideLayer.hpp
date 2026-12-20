#pragma once

#include <foundry/Export.hpp>
#include <foundry/black/Physics.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace foundry::debug
{
    /// A box outlined in the level.
    struct GuideBox
    {
        black::Vector3 Centre; ///< Its middle, in world metres.
        black::Vector3 Half;   ///< Half its size along its own axes.
        float Heading;         ///< Its turn about the vertical in radians, as a character's.
        black::Vector4 Tint;   ///< Red, green, blue and opacity, up to one.
        bool Facing;           ///< Whether an arrow shows where it faces.
    };

    /// The outlines an editor shows over the level, from its making to its end.
    ///
    /// @note Title-thread only, as the editors' tabs are.
    class FOUNDRY_API GuideLayer
    {
    public:
        /// Starts without outlines.
        GuideLayer();
        /// Takes the outlines away.
        ~GuideLayer();
        /// Its place among the layers is its own.
        GuideLayer(const GuideLayer&) = delete;
        /// Its place among the layers is its own.
        GuideLayer& operator=(const GuideLayer&) = delete;

        /// Replaces the outlines.
        ///
        /// @param outlines The boxes to show from now on, or none.
        void Set(std::vector<GuideBox> outlines) noexcept;

        /// @return The outlines shown.
        std::span<const GuideBox> Get() const noexcept
        {
            return boxes;
        }

        /// @return Every layer, null where one has gone.
        static std::span<GuideLayer* const> Registered() noexcept;

    private:
        std::vector<GuideBox> boxes; ///< The outlines.
        std::size_t slot;            ///< Its place among the layers.
    };
}
