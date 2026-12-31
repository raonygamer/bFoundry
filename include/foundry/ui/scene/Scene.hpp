#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/scene/SceneInput.hpp>

#include <cstdint>
#include <memory>

/// Scenes: screens and overlays drawn over the game at each frame's end, each a tree of nodes
/// laid out and drawn by their components, run by the SceneManager on the title's thread.
///
/// @see docs/ui-scenes.md
namespace foundry::ui::scene
{
    class DrawList;
    class SceneManager;

    /// Where a scene stands on the stack: the player's HUD, then the screens, as the front end's
    /// pages, then over them all the overlays, as the debug overlay, which a screen pushed later
    /// stays under.
    enum class SceneLayer : std::uint8_t
    {
        HUD,    ///< The player's HUD, under every screen.
        Screen, ///< A screen, under every overlay.
        Overlay ///< An overlay, over every screen.
    };

    /// The time a scene's frame is run at.
    struct FrameTime
    {
        float Delta = 0.f; ///< Seconds since the last frame, at most a tenth of one.
        double Time = 0.0; ///< Seconds since the stack started.
    };

    /// A screen on the scene stack, full or over the others: what it draws and how it takes
    /// the input.
    ///
    /// Subclassed by the runtime and by mods; owned by the stack while on it.
    ///
    /// Its nodes are drawn each frame it shows, under what its Draw adds; their drawing is
    /// recorded again only where it changed. The root covers the game canvas and holds a
    /// CanvasScaler, MatchHeight at 1080 lines, so that the root's children are laid out in
    /// canvas units; a scene changes it through GetNodes().Edit<CanvasScaler>(GetNodes().GetRoot()).
    /// What Draw adds is in the game canvas's units, 480 high, as the painter's size says.
    ///
    /// @note On the title's thread only, as all scene code is.
    /// @see SceneManager, docs/ui-scenes.md
    class FOUNDRY_API Scene
    {
    public:
        /// Destroys its nodes.
        virtual ~Scene();
        /// Keeps a scene's node tree and recording under one owner.
        Scene(const Scene&) = delete;
        /// Prevents replacing a scene behind the stack's callbacks.
        Scene& operator=(const Scene&) = delete;

        /// Its tree of nodes, whose root covers the game canvas.
        ///
        /// @return The tree, which lives as long as the scene.
        NodeTree& GetNodes() noexcept
        {
            return nodes;
        }

        /// Its tree of nodes, whose root covers the game canvas.
        ///
        /// @return The tree, which lives as long as the scene.
        const NodeTree& GetNodes() const noexcept
        {
            return nodes;
        }

        /// The stack it is on.
        ///
        /// @return The stack, or null where it is on none.
        SceneManager* GetManager() const noexcept
        {
            return manager;
        }

        /// Takes it off its stack, which then destroys it.
        ///
        /// Nothing where it is on no stack.
        ///
        /// @note Called within the stack's frame, as from Update, it takes effect once the
        /// frame ends, so the scene lives until then.
        void Close();

        /// Whether input stops at it: the scenes below and the game get none.
        ///
        /// @return True where it is modal, as a scene is made.
        bool IsModal() const noexcept
        {
            return modal;
        }

        /// Whether it covers the screen: the scenes below are not drawn.
        ///
        /// @return True where it is opaque; a scene is made not.
        bool IsOpaque() const noexcept
        {
            return opaque;
        }

        /// Whether the game's Apt menus are not drawn while it is on the stack.
        ///
        /// @return True where it hides them; a scene is made not to.
        bool HidesMenus() const noexcept
        {
            return hidesMenus;
        }

        /// Whether it wants what the keys type.
        ///
        /// While the top scene that wants text has no modal scene over it, what the keys
        /// type is gathered, and they press nothing of the controller's.
        ///
        /// @return True where it wants text; a scene is made not to.
        /// @see SceneInput::GetText
        bool WantsText() const noexcept
        {
            return wantsText;
        }

        /// Sets whether input stops at it.
        ///
        /// @param blocks True for the scenes below and the game to get no input.
        /// @see IsModal
        void SetModal(bool blocks) noexcept
        {
            modal = blocks;
        }

        /// Sets whether it covers the screen.
        ///
        /// @param covers True for the scenes below not to be drawn.
        /// @see IsOpaque
        void SetOpaque(bool covers) noexcept
        {
            opaque = covers;
        }

        /// Sets whether the game's Apt menus are hidden while it is on the stack.
        ///
        /// @param hides True to hide them.
        /// @see HidesMenus
        void SetHidesMenus(bool hides) noexcept
        {
            hidesMenus = hides;
        }

        /// Sets whether it wants what the keys type.
        ///
        /// @param wants True to gather text while it is the top scene that wants it.
        /// @see WantsText
        void SetWantsText(bool wants) noexcept
        {
            wantsText = wants;
        }

        /// The layer it stands in on the stack.
        ///
        /// @return Its layer, SceneLayer::Screen as a scene is made.
        SceneLayer GetLayer() const noexcept
        {
            return layer;
        }

        /// Whether it takes input.
        ///
        /// One that does not updates with none, its focus left as it is, and passes what it
        /// is given on to the scenes below and the game, unless modal.
        ///
        /// @return True where it takes input, as a scene is made.
        bool IsInteractive() const noexcept
        {
            return interactive;
        }

        /// Sets whether it takes input.
        ///
        /// @param takesInput False for it to update with none and pass its input on.
        /// @see IsInteractive
        void SetInteractive(bool takesInput) noexcept
        {
            interactive = takesInput;
        }

        /// Sets the layer it stands in on the stack.
        ///
        /// @param stackLayer The layer.
        /// @note Takes effect only before it is pushed; on the stack, it stays where it is.
        void SetLayer(SceneLayer stackLayer) noexcept
        {
            layer = stackLayer;
        }

        /// The node with a Selectable the focus is on.
        ///
        /// @return The node, or none where nothing has the focus.
        /// @see docs/ui-scenes.md, "Focus and pointer"
        NodeID GetFocused() const noexcept
        {
            return focused;
        }

        /// Moves the focus to a node, running the Selectable::OnBlur of the one it leaves and
        /// the Selectable::OnFocus of the one it takes.
        ///
        /// @param node The node to focus, or none to take the focus off where it is. Where
        /// @p node is dead or has no Selectable, nothing changes.
        /// @note Where OnBlur moves the focus again, OnFocus of @p node is not run.
        void Focus(NodeID node);

        /// Called where Back was pressed, and nothing above or in its Update took it.
        ///
        /// @return Whether it took the press; false unless overridden.
        virtual bool Back()
        {
            return false;
        }

    protected:
        /// Makes a scene with a tree whose root holds a CanvasScaler.
        Scene();

        /// Called once it is pushed onto the stack.
        virtual void Enter()
        {
        }

        /// Called once it is taken off the stack; it is destroyed after.
        virtual void Exit()
        {
        }

        /// Called when another scene of its layer goes on top of it.
        virtual void Pause()
        {
        }

        /// Called when it is the top of its layer again.
        virtual void Resume()
        {
        }

        /// Called each frame, from the top of the stack down, with the frame's time and the
        /// input the scenes above have left it, before its nodes are laid out.
        ///
        /// It takes from the input what it uses; where it is not interactive, the input is
        /// empty.
        virtual void Update(const FrameTime&, SceneInput&)
        {
        }

        /// Called each frame it shows, from the bottom of the stack up, after its nodes'
        /// drawing, with a painter in the game canvas's units and the frame's time.
        virtual void Draw(Painter&, const FrameTime&)
        {
        }

    private:
        /// Lets the stack manage scene membership, lifecycle and cached drawings.
        friend class SceneManager;

        NodeTree nodes;                        ///< Its nodes.
        std::unique_ptr<DrawList> drawn;       ///< Its nodes' drawing, as last recorded.
        bool recorded = false;                 ///< Whether drawn holds a recording yet.
        SceneManager* manager = nullptr;       ///< The stack it is on, or null.
        bool modal = true;                     ///< Whether input stops at it.
        bool opaque = false;                   ///< Whether it covers the scenes below.
        bool hidesMenus = false;               ///< Whether it hides the game's Apt menus.
        bool wantsText = false;                ///< Whether it wants what the keys type.
        SceneLayer layer = SceneLayer::Screen; ///< The layer it stands in.
        bool interactive = true;               ///< Whether it takes input.
        NodeID focused;                        ///< The node the focus is on, or none.
    };
}
