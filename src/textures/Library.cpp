#include "Library.hpp"
#include "ImageFiles.hpp"
#include <algorithm>
#include <array>
#include <blackout/ServiceRef.hpp>
#include <charconv>
#include <cstdio>
#include <fstream>
#include <json.hpp>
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

        std::string utf8(const fs::path& path)
        {
            const auto text = path.generic_u8string();
            return { reinterpret_cast<const char*>(text.data()), text.size() };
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
                    m_Sources.push_back({ name, source->Priority, false });
            for (const auto& name : m_Registry.files())
                if (blackout::ServiceRef<blackout::TextureFiles> source(m_API, name.c_str()); source)
                    m_Sources.push_back({ name, source->Priority, true });
            restart();
        }
        std::lock_guard lock(m_Mutex);
        if (m_Registry.arrivals() != m_SeenArrivals)
        {
            m_SeenArrivals = m_Registry.arrivals();
            ++m_Arrivals;
            std::erase_if(m_Entries, [](const auto& entry)
            {
                return entry.second.Missing;
            });
        }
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

    std::uint64_t Library::arrivals() const
    {
        return m_Arrivals;
    }

    Catalog& Library::catalog()
    {
        return m_Catalog;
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
            m_Export = m_Registry.dumps();
            m_ExportNext = 0;
        }
        m_Dumped.clear();
        ++m_Revision;
        m_Wake.notify_all();
    }

    Library::Choices Library::choose(const blackout::TextureInfo& info)
    {
        return candidates(info);
    }

    std::vector<Library::Candidate> Library::candidates(const blackout::TextureInfo& info)
    {
        std::vector<Candidate> result;
        if (m_Indexed)
            if (const auto file = m_Indexed->find(info.Key); file != m_Indexed->end())
                result.push_back({ file->second.Path, {}, file->second.Priority });
        for (const auto& source : m_Sources)
        {
            if (source.Files)
            {
                char path[1024]{};
                if (blackout::ServiceRef<blackout::TextureFiles> live(m_API, source.Service.c_str()); live && live->Path(info, path, sizeof(path)) && *path)
                    result.push_back({ utf8Path(path), {}, source.Priority });
            }
            else if (blackout::ServiceRef<blackout::TextureSource> live(m_API, source.Service.c_str()); live && live->Wants(info))
                result.push_back({ {}, source.Service, source.Priority });
        }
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
                bool scanning{}, exporting{};
                {
                    std::unique_lock lock(m_Mutex);
                    if (!m_Wake.wait(lock, stop, [&]
                    {
                        return m_Scan || !m_Jobs.empty() || !m_Export.empty();
                    }))
                        break;
                    if (m_Scan)
                    {
                        m_Scan = false;
                        m_Scanning = scanning = true;
                        folders = m_ScanFolders;
                        generation = m_Generation;
                    }
                    else if (!m_Jobs.empty())
                    {
                        job = std::move(m_Jobs.front());
                        m_Jobs.pop_front();
                    }
                    else
                        exporting = true;
                }
                try
                {
                    if (scanning)
                        scan(folders, generation, stop);
                    else if (exporting)
                        exportNext(files);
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
                if (imageFile(entry->path()) && entry->is_regular_file(error))
                    found.push_back(entry->path());
            }
            std::ranges::sort(found);
            index(folder, found, *files);
            remap(folder, *files);
            const auto message = "Textures: " + std::to_string(found.size()) + " replacement files in " + folder.Directory;
            m_API.log(message.c_str());
        }
        std::lock_guard lock(m_Mutex);
        if (generation == m_Generation)
            m_Files = std::move(files);
    }

    void Library::index(const Folder& folder, const std::vector<fs::path>& found, Files& files)
    {
        const auto root = utf8Path(folder.Directory);
        std::vector<std::pair<std::string, const fs::path*>> named;
        for (const auto& path : found)
        {
            if (const auto key = keyOf(path))
                files.try_emplace(key, File{ path, folder.Priority });
            else
                named.emplace_back(utf8(path.lexically_relative(root).replace_extension()), &path);
        }
        if (named.empty())
            return;
        m_Catalog.entries(m_API);
        // a file on a texture's own path wins over one that only carries its name
        std::ranges::stable_partition(named, [](const auto& entry)
        {
            return entry.first.find('/') != std::string::npos;
        });
        for (const auto& [target, path] : named)
            for (const auto key : m_Catalog.resolve(target)) files.try_emplace(key, File{ *path, folder.Priority });
    }

    void Library::remap(const Folder& folder, Files& files)
    {
        const auto root = utf8Path(folder.Directory);
        std::ifstream stream(root / "remap.json", std::ios::binary);
        if (!stream)
            return;
        const auto document = nlohmann::json::parse(stream, nullptr, false, true);
        if (!document.is_object())
        {
            m_API.log(("Textures: remap.json is not a JSON object in " + folder.Directory).c_str());
            return;
        }
        m_Catalog.entries(m_API);
        for (const auto& [name, value] : document.items())
        {
            const auto path = root / utf8Path(name);
            std::error_code error;
            if (!imageFile(path) || !fs::is_regular_file(path, error))
            {
                m_API.log(("Textures: remap.json names a missing image, " + name).c_str());
                continue;
            }
            const auto targets = value.is_array() ? value : nlohmann::json::array({ value });
            for (const auto& entry : targets)
            {
                if (!entry.is_string())
                    continue;
                const auto target = entry.get<std::string>();
                auto keys = m_Catalog.resolve(target);
                if (keys.empty() && target.size() == 16)
                    if (const auto key = keyOf(utf8Path(target)))
                        keys.push_back(key);
                if (keys.empty())
                    m_API.log(("Textures: remap.json target matches no texture, " + target).c_str());
                for (const auto key : keys) files.try_emplace(key, File{ path, folder.Priority });
            }
        }
    }

    void Library::exportNext(ImageFiles& files)
    {
        const auto& entries = m_Catalog.entries(m_API);
        std::vector<std::string> directories;
        std::size_t index{};
        {
            std::lock_guard lock(m_Mutex);
            if (m_ExportNext >= entries.size())
            {
                m_Export.clear();
                return;
            }
            index = m_ExportNext++;
            directories = m_Export;
        }
        const auto& entry = entries[index];
        Image image;
        for (const auto& directory : directories)
        {
            const auto folder = utf8Path(directory);
            std::error_code error;
            if (std::ranges::all_of(entry.Paths, [&](const std::string& path)
            {
                return fs::exists(folder / utf8Path(path + ".png"), error);
            }))
                continue;
            if (image.empty() && !m_Catalog.read(m_API, entry, image))
                return;
            write(files, folder, entry.Key, image);
        }
    }

    void Library::write(ImageFiles& files, const fs::path& folder, std::uint64_t key, const Image& image)
    {
        std::vector<fs::path> paths;
        if (const auto* entry = m_Catalog.find(key))
            for (const auto& path : entry->Paths) paths.push_back(folder / utf8Path(path + ".png"));
        else
        {
            const auto size = image.view();
            std::array<char, 64> name{};
            std::snprintf(name.data(), name.size(), "%ux%u.%016llx.png", size.Width, size.Height, static_cast<unsigned long long>(key));
            paths.push_back(folder / "other" / name.data());
        }
        std::error_code error;
        const auto existing = std::ranges::find_if(paths, [&](const fs::path& path)
        {
            return fs::exists(path, error);
        });
        const auto first = existing == paths.end() ? paths.front() : *existing;
        fs::create_directories(first.parent_path(), error);
        if (existing == paths.end() && !files.savePNG(first, image))
        {
            m_API.log(("Textures: cannot write " + utf8(first)).c_str());
            return;
        }
        // one file under every name, or a copy where the file system has no hard links
        for (const auto& path : paths)
        {
            if (fs::exists(path, error))
                continue;
            fs::create_directories(path.parent_path(), error);
            fs::create_hard_link(first, path, error);
            if (error)
                fs::copy_file(first, path, error);
        }
    }

    void Library::process(ImageFiles& files, Job& job)
    {
        if (job.Original && !job.Original->decode())
            return;
        dump(files, job);
        if (job.Candidates.empty())
            return;
        auto image = produce(m_API, files, job.Info, job.Candidates, job.Original.get());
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

    std::unique_ptr<Image> Library::produce(const blackout::ModAPI& api, ImageFiles& files, const blackout::TextureInfo& info, const Choices& choices, const Image* original)
    {
        for (const auto& candidate : choices)
        {
            auto image = std::make_unique<Image>();
            if (!candidate.File.empty())
            {
                if (files.load(candidate.File, *image))
                    return image;
                const auto name = candidate.File.u8string();
                api.log((std::string("Textures: cannot read ") + reinterpret_cast<const char*>(name.c_str())).c_str());
                continue;
            }
            blackout::ServiceRef<blackout::TextureSource> source(api, candidate.Service.c_str());
            if (!source || !original)
                continue;
            const blackout::TextureOutput output{ image.get(), [](void* context, const blackout::TextureImage& submitted)
            {
                return static_cast<Image*>(context)->assign(submitted);
            } };
            if (source->Load(info, original->view(), output) && !image->empty())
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
        m_Catalog.entries(m_API);
        for (const auto& directory : job.Dumps) write(files, utf8Path(directory), job.Info.Key, *job.Original);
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
