#pragma once

#include <foundry/ui/scene/Scene.hpp>

#include <bjit/Memory.hpp>

#include <array>

namespace foundry::ui::screens
{
    // The loading screen: bullets flying up across the screen and glinting, as the front
    // end's loading_screen movie has them. Its bullets fill the display's shape whatever
    // UI SCALE.
    class LoadingScene final : public scene::Scene
    {
    public:
        // texture is the Direct3D header of the movie's texture page, of the bullet and its
        // glint.
        explicit LoadingScene(bjit::Address texture);

    protected:
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        static constexpr std::size_t BulletCount = 8;

        scene::NodeID m_Field;
        std::array<scene::NodeID, BulletCount> m_Bullets;
        float m_Stretch = 0.f;
    };
}
