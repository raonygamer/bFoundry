#pragma once
#include "SceneLoader.hpp"
#include "preview/Preview.hpp"
#include "preview/render/PreviewRenderer.hpp"
#include <atomic>
#include <chrono>
#include <mutex>
#include <optional>

namespace preview
{
    class PreviewWindow
    {
    public:
        explicit PreviewWindow(const blackout::ModAPI& api);
        // any thread
        void request(const Opening& opening);
        void advance();
        void stop();
        // presentation thread
        void record(const blackout::OutputFrame& frame);

    private:
        using Clock = std::chrono::steady_clock;

        void follow(const blackout::OutputFrame& frame, bool worldBehind, float seconds);
        Quality quality() const;

        const blackout::ModAPI& m_API;
        std::mutex m_Mutex; // over the opening and when it was asked for
        Opening m_Opening{};
        Clock::time_point m_Asked{};
        std::atomic<unsigned> m_Advances{};
        SceneLoader m_Loader;
        PreviewRenderer m_Renderer;
        std::optional<std::size_t> m_Requested, m_Shown; // views: the viewpoints, then the game's world
        unsigned m_Seen{};
        std::size_t m_View{};
        bool m_Open{};
        // how far the first view has appeared, and how bright the one on screen is
        float m_Appeared{}, m_Brightness{};
        std::optional<SceneLoader::Result> m_Ready; // read and waiting for the view on screen to go dark
        Clock::time_point m_Last{};
    };
}
