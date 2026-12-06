#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/scene/SceneInput.hpp>

namespace foundry::ui::scene
{
    class SceneManager;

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
    class FOUNDRY_API Scene
    {
    public:
        virtual ~Scene();
        Scene(const Scene&) = delete;
        Scene& operator=(const Scene&) = delete;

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

        // It is part of the game's picture, as a scene standing in for a movie of the game's:
        // the game's screen fade, as its transitions' fade to and from black, dims it as it
        // dims the game.
        bool fadesWithGame() const noexcept
        {
            return m_FadesWithGame;
        }

        // While the top modal scene wants text, what the keys type is gathered.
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

        void setFadesWithGame(bool fades) noexcept
        {
            m_FadesWithGame = fades;
        }

        void setWantsText(bool wants) noexcept
        {
            m_WantsText = wants;
        }

    protected:
        Scene() = default;

        // Pushed onto the stack.
        virtual void enter()
        {
        }

        // Taken off it; destroyed after.
        virtual void exit()
        {
        }

        // Another scene went on top of it.
        virtual void pause()
        {
        }

        // It is the top again.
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

        SceneManager* m_Manager = nullptr;
        bool m_Modal = true;
        bool m_Opaque = false;
        bool m_HidesMenus = false;
        bool m_WantsText = false;
        bool m_FadesWithGame = false;
    };
}
