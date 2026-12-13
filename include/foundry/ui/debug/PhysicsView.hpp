#pragma once

#include <foundry/debug/PhysicsTrace.hpp>
#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::scene
{
    class Painter;
}

namespace foundry::ui::debug
{
    /// Solver inspection from one retained step. All projection uses captured positions.
    struct FOUNDRY_API PhysicsView
    {
        /// Table paired with the orthographic view.
        enum class Table
        {
            Bodies,   ///< Per-step motion and world origins.
            Contacts, ///< Narrow-phase points and normals.
            Joints    ///< Linked bodies including character ragdolls.
        };

        scene::TextFont Font;                                    ///< Face borrowed from the hosting scene.
        std::shared_ptr<const foundry::debug::PhysicsStep> Step; ///< Selected solver records.
        Table Showing = Table::Bodies;                           ///< Active table.
        std::size_t First = 0;                                   ///< First visible table entry.
        bool Side = false;                                       ///< Project along X instead of Z.

        /// @param wheel Vertical notches to scroll through the table.
        /// @param size Current viewport dimensions.
        void Scroll(float wheel, scene::Point size);
        /// @param painter Recorder in the component's coordinates.
        /// @param size Logical dimensions.
        void Draw(scene::Painter& painter, scene::Point size) const;

    private:
        /// @return Number of rows in this table.
        std::size_t Count() const;
        /// @param index Visible record within the selected table.
        /// @return Text for the numeric columns.
        std::string Row(std::size_t index) const;
        /// @param painter Scene recorder.
        /// @param bounds Rectangle containing only the projection.
        void Project(scene::Painter& painter, scene::Rect bounds) const;
    };
}
