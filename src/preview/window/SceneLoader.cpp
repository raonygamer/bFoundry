#include "SceneLoader.hpp"
#include "textures/ImageFiles.hpp"
#include <algorithm>
#include <blackout/DiscReader.hpp>
#include <blackout/ServiceRef.hpp>
#include <cstdio>
#include <objbase.h>
#include <string>
#include <windows.h>

namespace preview
{
    namespace
    {
        constexpr std::uint32_t s_MaximumContainer = 64u << 20;

        template <class Visit>
        bool read(const blackout::DiscReader& disc, const std::string& path, Visit&& visit)
        {
            return disc.visit(path.c_str(), s_MaximumContainer, &visit, [](void* context, const std::uint8_t* bytes, std::uint32_t size)
            {
                return (*static_cast<std::remove_reference_t<Visit>*>(context))(std::span{ bytes, size });
            });
        }
    }

    SceneLoader::SceneLoader(const blackout::ModAPI& api) :
        m_API(api)
    {
    }

    void SceneLoader::request(std::size_t view)
    {
        std::lock_guard lock(m_Mutex);
        m_Wanted = view;
        m_Replacing.reset();
        m_Finished.reset();
        start();
        m_Wake.notify_all();
    }

    void SceneLoader::replace(Result result, Choices choices)
    {
        std::lock_guard lock(m_Mutex);
        m_Replacing = Replacing{ std::move(result), std::move(choices) };
        m_Finished.reset();
        start();
        m_Wake.notify_all();
    }

    void SceneLoader::start()
    {
        if (!m_Worker.joinable())
            m_Worker = std::jthread([this](std::stop_token stop)
            {
                run(std::move(stop));
            });
    }

    std::optional<SceneLoader::Result> SceneLoader::take()
    {
        std::lock_guard lock(m_Mutex);
        auto result = std::move(m_Finished);
        m_Finished.reset();
        return result;
    }

    void SceneLoader::stop()
    {
        m_Worker = {};
    }

    void SceneLoader::run(std::stop_token stop)
    {
        // replacement images are read with Windows Imaging Component
        const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        std::unique_lock lock(m_Mutex);
        while (m_Wake.wait(lock, stop, [this]
        {
            return m_Wanted.has_value() || m_Replacing.has_value();
        }))
        {
            if (m_Wanted)
            {
                const auto view = *m_Wanted;
                m_Wanted.reset();
                lock.unlock();
                std::unique_ptr<PreviewScene> scene;
                try
                {
                    scene = load(s_Viewpoints[view]);
                }
                catch (const std::exception& error)
                {
                    m_API.log((std::string("Preview: ") + error.what()).c_str());
                }
                lock.lock();
                // another view was asked for meanwhile
                if (!m_Wanted && !m_Replacing)
                    m_Finished = Result{ view, std::move(scene) };
                continue;
            }
            auto work = std::move(*m_Replacing);
            m_Replacing.reset();
            lock.unlock();
            try
            {
                substitute(*work.Scene.Scene, work.Choices);
                work.Scene.Replaced = true;
            }
            catch (const std::exception& error)
            {
                m_API.log((std::string("Preview: ") + error.what()).c_str());
            }
            lock.lock();
            if (work.Scene.Replaced && !m_Wanted && !m_Replacing)
                m_Finished = std::move(work.Scene);
        }
        lock.unlock();
        if (com)
            CoUninitialize();
    }

    void SceneLoader::substitute(PreviewScene& scene, const Choices& choices) const
    {
        textures::ImageFiles files;
        for (std::size_t i = 0; i < choices.size() && i < scene.Textures.size(); ++i)
        {
            if (choices[i].empty())
                continue;
            // sources are given the original as BGRA8 with every level, as the renderer gives it to them
            std::optional<textures::Image> original;
            if (std::ranges::any_of(choices[i], [](const auto& choice)
            {
                return choice.File.empty();
            }))
            {
                original = scene.Textures[i];
                if (!original->decode())
                    original.reset();
            }
            if (auto image = textures::Library::produce(m_API, files, scene.Identities[i], choices[i], original ? &*original : nullptr))
                scene.Textures[i] = std::move(*image);
        }
    }

    std::unique_ptr<PreviewScene> SceneLoader::load(const Viewpoint& view) const
    {
        blackout::ServiceRef<blackout::DiscReader> disc(m_API, blackout::DiscReaderService);
        if (!disc)
            return {};
        auto scene = std::make_unique<PreviewScene>();
        char folder[32];
        std::snprintf(folder, sizeof(folder), "levels/level_%02d/", view.Level);
        bool drawn = false;
        for (const auto unit : view.Units)
        {
            if (!unit)
                continue;
            char name[32];
            std::snprintf(name, sizeof(name), "Unit_%02d.bin", unit);
            read(*disc, std::string(folder) + name, [&](std::span<const std::uint8_t> bytes)
            {
                drawn |= scene->addUnit(bytes);
                return true;
            });
        }
        read(*disc, std::string(folder) + "LevelDat.bin", [&](std::span<const std::uint8_t> bytes)
        {
            scene->addSky(bytes);
            return true;
        });
        return drawn ? std::move(scene) : nullptr;
    }
}
