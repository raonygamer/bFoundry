#include "Library.hpp"
#include "ImageFiles.hpp"
#include <algorithm>
#include <array>
#include <blackout/ServiceRef.hpp>
#include <charconv>
#include <cstdio>
#include <windows.h>

namespace textures
{
    namespace
    {
        namespace fs = std::filesystem;

        constexpr std::size_t s_MaximumJobs = 128;
        // finished images the renderer has not collected, oldest dropped past this
        constexpr std::size_t s_MaximumWaiting = 256u << 20;

        fs::path utf8Path(const std::string& value)
        {
            return reinterpret_cast<const char8_t*>(value.c_str());
        }

        // the key written as the last sixteen characters of a file's name, 0 without one
        std::uint64_t keyOf(const fs::path& path)
        {
            const auto stem = path.stem().u8string();
            if (stem.size() < 16)
                return 0;
            const auto* end = reinterpret_cast<const char*>(stem.data()) + stem.size();
            std::uint64_t key = 0;
            const auto result = std::from_chars(end - 16, end, key, 16);
            return result.ec == std::errc{} && result.ptr == end ? key : 0;
        }

        bool imageFile(const fs::path& path)
        {
            auto extension = path.extension().wstring();
            std::ranges::transform(extension, extension.begin(), towlower);
            return extension == L".dds" || extension == L".png";
        }

        bool copyImage(Image& to, const blackout::TextureOriginal& original)
        {
            struct Copy
            {
                Image* Target;
                bool Done;
            } copy{ &to, false };

            return original.read(&copy, [](void* receiver, const blackout::TextureImage& image)
            {
                auto& target = *static_cast<Copy*>(receiver);
                target.Done = target.Target->assign(image);
            }) && copy.Done;
        }
    }

    Library::Library(const blackout::ModAPI& api) :
        m_API(api),
        m_Worker([this](std::stop_token stop)
    {
        run(std::move(stop));
    })
    {
    }

    Library::~Library()
    {
        m_Worker.request_stop();
        m_Wake.notify_all();
    }

    std::uint64_t Library::revision()
    {
        if (m_Registry.refresh(m_API))
        {
            m_Sources.clear();
            for (const auto& name : m_Registry.sources())
                if (blackout::ServiceRef<blackout::TextureSource> source(m_API, name.c_str()); source)
                    m_Sources.push_back({ name, source->Priority });
            restart();
        }
        std::lock_guard lock(m_Mutex);
        // nothing is asked until the folders have been read, so a first answer is never "no file" by mistake
        if (m_Registry.empty() || m_Scan || m_Scanning)
            return 0;
        if (m_Indexed != m_Files)
        {
            m_Indexed = m_Files;
            ++m_Revision;
        }
        return m_Revision;
    }

    void Library::restart()
    {
        {
            std::lock_guard lock(m_Mutex);
            ++m_Generation;
            m_Jobs.clear();
            m_Entries.clear();
            m_Waiting = 0;
            m_ScanFolders = m_Registry.folders();
            m_Scan = true;
        }
        m_Dumped.clear();
        ++m_Revision;
        m_Wake.notify_all();
    }

    std::vector<Library::Candidate> Library::candidates(const blackout::TextureInfo& info)
    {
        std::vector<Candidate> result;
        if (m_Indexed)
            if (const auto file = m_Indexed->find(info.Key); file != m_Indexed->end())
            {
                int priority = 0;
                for (const auto& folder : m_Registry.folders())
                    if (file->second.native().starts_with(utf8Path(folder.Directory).native()))
                    {
                        priority = folder.Priority;
                        break;
                    }
                result.push_back({ file->second, {}, priority });
            }
        for (const auto& source : m_Sources)
            if (blackout::ServiceRef<blackout::TextureSource> live(m_API, source.Service.c_str()); live && live->Wants(info))
                result.push_back({ {}, source.Service, source.Priority });
        std::ranges::stable_sort(result, std::ranges::greater{}, &Candidate::Priority);
        return result;
    }

    blackout::TextureResolution Library::resolve(const blackout::GuestTexture& texture, const blackout::TextureOriginal& original, std::uint64_t& key, blackout::ResolvedTexture& result)
    {
        using enum blackout::TextureResolution;
        if (!key)
            key = blackout::textureKey(texture);
        const blackout::TextureInfo info{ key, texture.Width, texture.Height, texture.Levels, texture.Format, texture.Palette != nullptr };

        Job job;
        for (const auto& directory : m_Registry.dumps())
            if (!m_Dumped.contains(directory + '|' + std::to_string(key)))
                job.Dumps.push_back(directory);

        bool known{}, full{};
        {
            std::lock_guard lock(m_Mutex);
            full = m_Jobs.size() >= s_MaximumJobs;
            if (const auto found = m_Entries.find(key); found != m_Entries.end())
            {
                known = true;
                auto& entry = found->second;
                if (entry.Missing && job.Dumps.empty())
                    return Original;
                if (entry.Result && job.Dumps.empty())
                {
                    auto* image = entry.Result.release();
                    m_Waiting -= image->bytes();
                    m_Entries.erase(found);
                    result = { image->view(), image };
                    return Replaced;
                }
                if (job.Dumps.empty())
                    return Pending;
            }
        }
        if (!known)
            job.Candidates = candidates(info);
        if (job.Candidates.empty() && job.Dumps.empty())
            return Original;
        if (full)
            return Pending;
        const bool needsOriginal = !job.Dumps.empty() || std::ranges::any_of(job.Candidates, [](const Candidate& candidate)
        {
            return candidate.File.empty();
        });
        if (needsOriginal)
        {
            job.Original = std::make_shared<Image>();
            if (!copyImage(*job.Original, original))
                return Original;
        }
        job.Info = info;
        for (const auto& directory : job.Dumps) m_Dumped.insert(directory + '|' + std::to_string(key));
        const bool replaces = !job.Candidates.empty();
        {
            std::lock_guard lock(m_Mutex);
            job.Generation = m_Generation;
            if (replaces)
                m_Entries.try_emplace(key);
            m_Jobs.push_back(std::move(job));
        }
        m_Wake.notify_all();
        return replaces || known ? Pending : Original;
    }

    void Library::release(void* lease)
    {
        delete static_cast<Image*>(lease);
    }

    void Library::run(std::stop_token stop)
    {
        const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        {
            ImageFiles files;
            while (!stop.stop_requested())
            {
                Job job;
                std::vector<Folder> folders;
                std::uint64_t generation{};
                bool scanning{};
                {
                    std::unique_lock lock(m_Mutex);
                    if (!m_Wake.wait(lock, stop, [&]
                    {
                        return m_Scan || !m_Jobs.empty();
                    }))
                        break;
                    if (m_Scan)
                    {
                        m_Scan = false;
                        m_Scanning = scanning = true;
                        folders = m_ScanFolders;
                        generation = m_Generation;
                    }
                    else
                    {
                        job = std::move(m_Jobs.front());
                        m_Jobs.pop_front();
                    }
                }
                try
                {
                    if (scanning)
                        scan(folders, generation, stop);
                    else
                        process(files, job);
                }
                catch (const std::exception& error)
                {
                    m_API.log((std::string("Textures: ") + error.what()).c_str());
                }
                if (scanning)
                {
                    std::lock_guard lock(m_Mutex);
                    m_Scanning = false;
                }
            }
        }
        if (com)
            CoUninitialize();
    }

    void Library::scan(const std::vector<Folder>& folders, std::uint64_t generation, std::stop_token stop)
    {
        auto files = std::make_shared<Files>();
        // folders arrive highest priority first, and the first file for a key stays
        for (const auto& folder : folders)
        {
            std::vector<fs::path> found;
            std::error_code error;
            for (fs::recursive_directory_iterator entry(utf8Path(folder.Directory), fs::directory_options::skip_permission_denied, error), end; !error && entry != end; entry.increment(error))
            {
                if (stop.stop_requested())
                    return;
                if (imageFile(entry->path()) && keyOf(entry->path()) && entry->is_regular_file(error))
                    found.push_back(entry->path());
            }
            std::ranges::sort(found);
            for (const auto& path : found) files->try_emplace(keyOf(path), path);
            const auto message = "Textures: " + std::to_string(found.size()) + " replacement files in " + folder.Directory;
            m_API.log(message.c_str());
        }
        std::lock_guard lock(m_Mutex);
        if (generation == m_Generation)
            m_Files = std::move(files);
    }

    void Library::process(ImageFiles& files, Job& job)
    {
        if (job.Original && !job.Original->decode())
            return;
        dump(files, job);
        if (job.Candidates.empty())
            return;
        auto image = produce(files, job);
        std::lock_guard lock(m_Mutex);
        if (job.Generation != m_Generation)
            return;
        const auto found = m_Entries.find(job.Info.Key);
        if (found == m_Entries.end())
            return;
        found->second.Missing = !image;
        found->second.Order = ++m_Order;
        if (image)
            m_Waiting += image->bytes();
        found->second.Result = std::move(image);
        trim();
    }

    std::unique_ptr<Image> Library::produce(ImageFiles& files, Job& job)
    {
        for (const auto& candidate : job.Candidates)
        {
            auto image = std::make_unique<Image>();
            if (!candidate.File.empty())
            {
                if (files.load(candidate.File, *image))
                    return image;
                const auto name = candidate.File.u8string();
                m_API.log((std::string("Textures: cannot read ") + reinterpret_cast<const char*>(name.c_str())).c_str());
                continue;
            }
            blackout::ServiceRef<blackout::TextureSource> source(m_API, candidate.Service.c_str());
            if (!source || !job.Original)
                continue;
            const blackout::TextureOutput output{ image.get(), [](void* context, const blackout::TextureImage& submitted)
            {
                return static_cast<Image*>(context)->assign(submitted);
            } };
            if (source->Load(job.Info, job.Original->view(), output) && !image->empty())
            {
                image->buildMips();
                return image;
            }
        }
        return nullptr;
    }

    void Library::dump(ImageFiles& files, const Job& job)
    {
        if (job.Dumps.empty() || !job.Original)
            return;
        std::array<char, 64> name{};
        std::snprintf(name.data(), name.size(), "%ux%u_%016llx.png", job.Info.Width, job.Info.Height, static_cast<unsigned long long>(job.Info.Key));
        for (const auto& directory : job.Dumps)
        {
            const auto folder = utf8Path(directory);
            std::error_code error;
            fs::create_directories(folder, error);
            const auto path = folder / name.data();
            if (!fs::exists(path, error) && !files.savePNG(path, *job.Original))
                m_API.log((std::string("Textures: cannot write to ") + directory).c_str());
        }
    }

    void Library::trim()
    {
        while (m_Waiting > s_MaximumWaiting)
        {
            auto oldest = m_Entries.end();
            for (auto it = m_Entries.begin(); it != m_Entries.end(); ++it)
                if (it->second.Result && (oldest == m_Entries.end() || it->second.Order < oldest->second.Order))
                    oldest = it;
            if (oldest == m_Entries.end())
                return;
            m_Waiting -= oldest->second.Result->bytes();
            m_Entries.erase(oldest);
        }
    }
}
