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

    void SceneLoader::post(Job job)
    {
        std::lock_guard lock(m_Mutex);
        // reading another view, or letting the scene go, makes everything asked before it moot
        if (std::holds_alternative<Load>(job) || std::holds_alternative<Clear>(job))
        {
            m_Jobs.clear();
            m_Finished.clear();
        }
        m_Jobs.push_back(std::move(job));
        if (!m_Worker.joinable())
            m_Worker = std::jthread([this](std::stop_token stop)
            {
                run(std::move(stop));
            });
        m_Wake.notify_all();
    }

    void SceneLoader::load(std::size_t view)
    {
        post(Load{ view });
    }

    void SceneLoader::prepare(std::size_t view, ComPtr<ID3D12Device> device, Choices choices)
    {
        post(Prepare{ view, std::move(device), std::move(choices) });
    }

    void SceneLoader::patch(std::size_t view, ComPtr<ID3D12Device> device, std::vector<Change> changes)
    {
        post(Patch{ view, std::move(device), std::move(changes) });
    }

    void SceneLoader::clear()
    {
        post(Clear{});
    }

    std::optional<SceneLoader::Result> SceneLoader::take()
    {
        std::lock_guard lock(m_Mutex);
        if (m_Finished.empty())
            return std::nullopt;
        auto result = std::move(m_Finished.front());
        m_Finished.pop_front();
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
            return !m_Jobs.empty();
        }))
        {
            auto job = std::move(m_Jobs.front());
            m_Jobs.pop_front();
            lock.unlock();
            std::optional<Result> result;
            try
            {
                result = work(job);
            }
            catch (const std::exception& error)
            {
                m_API.log((std::string("Preview: ") + error.what()).c_str());
            }
            lock.lock();
            // a later view or a clear asked for meanwhile makes this moot
            const bool moot = std::ranges::any_of(m_Jobs, [](const Job& next)
            {
                return std::holds_alternative<Load>(next) || std::holds_alternative<Clear>(next);
            });
            if (result && !moot)
                m_Finished.push_back(std::move(*result));
        }
        lock.unlock();
        if (com)
            CoUninitialize();
    }

    std::optional<SceneLoader::Result> SceneLoader::work(Job& job)
    {
        if (std::holds_alternative<Clear>(job))
        {
            m_Scene.reset();
            m_SceneView.reset();
            m_Replaced.clear();
            return std::nullopt;
        }
        if (auto* load = std::get_if<Load>(&job))
        {
            m_Scene = read(s_Viewpoints[load->View]);
            m_SceneView = load->View;
            m_Replaced.clear();
            if (m_Scene)
                m_Replaced.resize(m_Scene->Textures.size());
            return Read{ load->View, m_Scene ? m_Scene->Identities : std::vector<blackout::TextureInfo>{} };
        }
        textures::ImageFiles files;
        if (auto* prepare = std::get_if<Prepare>(&job))
        {
            if (m_SceneView != prepare->View || !m_Scene || prepare->Choices.size() != m_Scene->Textures.size())
                return Prepared{ prepare->View };
            std::vector<const textures::Image*> images(m_Scene->Textures.size());
            for (std::size_t i = 0; i < images.size(); ++i) images[i] = produce(files, i, prepare->Choices[i]);
            auto scene = std::make_unique<SceneResources>();
            if (!scene->prepare(*prepare->Device.Get(), *m_Scene, images))
                scene.reset();
            return Prepared{ prepare->View, std::move(scene) };
        }
        auto& patch = std::get<Patch>(job);
        if (m_SceneView != patch.View || !m_Scene)
            return std::nullopt;
        std::vector<TextureUpload::Entry> entries;
        for (const auto& [slot, choices] : patch.Changes)
            if (slot < m_Scene->Textures.size())
                entries.push_back({ slot, produce(files, slot, choices)->view() });
        auto textures = std::make_unique<TextureUpload>();
        if (entries.empty() || !textures->prepare(*patch.Device.Get(), entries))
            return std::nullopt;
        return Patched{ patch.View, std::move(textures) };
    }

    const textures::Image* SceneLoader::produce(textures::ImageFiles& files, std::size_t slot, const textures::Library::Choices& choices)
    {
        auto& replaced = m_Replaced[slot];
        replaced.reset();
        if (choices.empty())
            return &m_Scene->Textures[slot];
        // sources are given the original as BGRA8 with every level, as the renderer gives it to them
        std::optional<textures::Image> original;
        if (std::ranges::any_of(choices, [](const auto& choice)
        {
            return choice.File.empty();
        }))
        {
            original = m_Scene->Textures[slot];
            if (!original->decode())
                original.reset();
        }
        replaced = textures::Library::produce(m_API, files, m_Scene->Identities[slot], choices, original ? &*original : nullptr);
        return replaced ? replaced.get() : &m_Scene->Textures[slot];
    }

    std::unique_ptr<PreviewScene> SceneLoader::read(const Viewpoint& view) const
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
            preview::read(*disc, std::string(folder) + name, [&](std::span<const std::uint8_t> bytes)
            {
                drawn |= scene->addUnit(bytes);
                return true;
            });
        }
        preview::read(*disc, std::string(folder) + "LevelDat.bin", [&](std::span<const std::uint8_t> bytes)
        {
            scene->addSky(bytes);
            return true;
        });
        return drawn ? std::move(scene) : nullptr;
    }
}
