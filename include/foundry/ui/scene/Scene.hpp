#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/scene/SceneInput.hpp>

#include <cstdint>
#include <memory>

namespace foundry::ui::scene
{
    class DrawList;
    class SceneManager;

    // Where a scene stands on the stack: the screens, as the front end's pages, then over
    // them all the overlays, as the debug overlay, which a screen pushed later stays under.
    enum class SceneLayer : std::uint8_t
    {
        Screen,
        Overlay
    };

    struct FrameTime
    {
        // Seconds since the last frame, at most a tenth of one.
        float Delta = 0.f;
        // Seconds since the stack started.
        double Time = 0.0;
    };

    // A screen on the scene stack, full or over the others: what it draws and how it takes
    // the input. Subclassed by the runtime and by mods; owned by the stack while on it. On
    // the title's thread. See docs/ui-scenes.md.
    //
    // Its nodes are drawn each frame it shows, under what its draw adds; their drawing is
    // recorded again only where it changed. The root covers the game canvas and holds a
    // CanvasScaler, MatchHeight at 1080 lines, so that the root's children are laid out in
    // canvas units; a scene changes it through nodes().edit<CanvasScaler>(nodes().root()).
    // What draw adds is in the game canvas's units, 480 high, as the painter's size says.
    class FOUNDRY_API Scene
    {
    public:
        virtual ~Scene();
        Scene(const Scene&) = delete;
        Scene& operator=(const Scene&) = delete;

        NodeTree& nodes() noexcept
        {
            return m_Nodes;
        }

        const NodeTree& nodes() const noexcept
        {
            return m_Nodes;
        }

        // The stack it is on, or null.
        SceneManager* manager() const noexcept
        {
            return m_Manager;
        }

        // Takes it off its stack, which then destroys it: once the stack's frame ends, where
        // called within it.
        void close();

        // Input stops at it: the scenes below and the game get none.
        bool modal() const noexcept
        {
            return m_Modal;
        }

        // It covers the screen: the scenes below are not drawn.
        bool opaque() const noexcept
        {
            return m_Opaque;
        }

        // The game's Apt menus are not drawn while it is on the stack.
        bool hidesMenus() const noexcept
        {
            return m_HidesMenus;
        }

        // While the top scene that wants text has no modal scene over it, what the keys
        // type is gathered, and they press nothing of the controller's.
        bool wantsText() const noexcept
        {
            return m_WantsText;
        }

        void setModal(bool modal) noexcept
        {
            m_Modal = modal;
        }

        void setOpaque(bool opaque) noexcept
        {
            m_Opaque = opaque;
        }

        void setHidesMenus(bool hides) noexcept
        {
            m_HidesMenus = hides;
        }

        void setWantsText(bool wants) noexcept
        {
            m_WantsText = wants;
        }

        SceneLayer layer() const noexcept
        {
            return m_Layer;
        }

        // Whether it takes input: one that does not updates with none, its focus left as it
        // is, and passes what it is given on to the scenes below and the game, unless modal.
        bool interactive() const noexcept
        {
            return m_Interactive;
        }

        void setInteractive(bool interactive) noexcept
        {
            m_Interactive = interactive;
        }

        // Before it is pushed; on the stack, it stays where it is.
        void setLayer(SceneLayer layer) noexcept
        {
            m_Layer = layer;
        }

        // The node with a Selectable the focus is on, or none. See docs/ui-scenes.md, "Focus
        // and pointer".
        NodeID focused() const noexcept
        {
            return m_Focused;
        }

        // Moves the focus to node, or takes it off where node is none: the Selectable it
        // leaves blurred, the one it takes focused. Nothing where node has no Selectable.
        void focus(NodeID node);

        // Back was pressed, and nothing above or in its update took it: whether it took it.
        // Takes none unless overridden.
        virtual bool back()
        {
            return false;
        }

    protected:
        Scene();

        // Pushed onto the stack.
        virtual void enter()
        {
        }

        // Taken off it; destroyed after.
        virtual void exit()
        {
        }

        // Another scene of its layer went on top of it.
        virtual void pause()
        {
        }

        // It is the top of its layer again.
        virtual void resume()
        {
        }

        // Each frame, with the input the scenes above have left it.
        virtual void update(const FrameTime&, SceneInput&)
        {
        }

        // Each frame it shows, from the bottom up.
        virtual void draw(Painter&, const FrameTime&)
        {
        }

    private:
        friend class SceneManager;

        NodeTree m_Nodes;
        // Its nodes' drawing, as last recorded.
        std::unique_ptr<DrawList> m_Drawn;
        bool m_Recorded = false;
        SceneManager* m_Manager = nullptr;
        bool m_Modal = true;
        bool m_Opaque = false;
        bool m_HidesMenus = false;
        bool m_WantsText = false;
        SceneLayer m_Layer = SceneLayer::Screen;
        bool m_Interactive = true;
        NodeID m_Focused;
    };
}
