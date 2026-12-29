#include <foundry/host/platform/Window.hpp>
#include <foundry/mods/CachePresets.hpp>
#include <foundry/mods/ZIPReader.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <miniz.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <format>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace foundry::mods
{
    namespace fs = std::filesystem;
    using ui::options::OptionPage;
    using ui::options::OptionRow;

    namespace
    {
        /// @param file Single leaf component.
        /// @param suffix Mod-specific extension.
        /// @return Whether this is a canonical 64-bit content hash.
        bool IsCacheFile(const fs::path& file, std::string_view suffix)
        {
            const auto name = file.string();
            return name.size() == 16 + suffix.size() && name.ends_with(suffix) && name.find_first_not_of("0123456789abcdef") == 16;
        }

        /// Temporary sibling directory cleaned on cancellation, failure and success.
        struct Staging
        {
            fs::path Path; ///< Newly created directory owned exclusively by this transfer.

            /// @param root Writable parent of the destination.
            explicit Staging(const fs::path& root) :
                Path(root / std::format(".transfer-{}", std::chrono::steady_clock::now().time_since_epoch().count()))
            {
                fs::create_directories(root);
                if (!fs::create_directory(Path))
                    throw std::runtime_error("Cache staging unavailable");
            }

            /// Remove the private staging directory, including any uncommitted files.
            ~Staging()
            {
                std::error_code error;
                fs::remove_all(Path, error);
            }
        };

        /// ZIP64 writer with bounded memory and filesystem-native paths.
        class Writer
        {
            std::ofstream file;      ///< Output stream owned until finalization.
            mz_zip_archive zip = {}; ///< miniz writer state.

        public:
            /// @param path Private temporary output.
            explicit Writer(const fs::path& path) :
                file(path, std::ios::binary)
            {
                zip.m_pIO_opaque = &file;
                zip.m_pWrite = [](void* context, mz_uint64 offset, const void* data, std::size_t length) -> std::size_t
                {
                    auto& stream = *static_cast<std::ofstream*>(context);
                    if (stream.tellp() != static_cast<std::streamoff>(offset))
                        stream.seekp(static_cast<std::streamoff>(offset));
                    stream.write(static_cast<const char*>(data), length);
                    return stream ? length : 0;
                };
                if (!file || !mz_zip_writer_init_v2(&zip, 0, MZ_ZIP_FLAG_WRITE_ZIP64))
                    throw std::runtime_error("Cannot create ZIP");
            }

            /// Release the ZIP writer before its output stream closes.
            ~Writer()
            {
                mz_zip_writer_end(&zip);
            }

            /// @param path Local cache entry.
            /// @param name Portable recipe and filename.
            void Add(const fs::path& path, const std::string& name)
            {
                std::ifstream input(path, std::ios::binary);
                const auto read = [](void* context, mz_uint64 offset, void* data, std::size_t length) -> std::size_t
                {
                    auto& stream = *static_cast<std::ifstream*>(context);
                    if (stream.eof())
                        return 0;
                    if (stream.tellg() != static_cast<std::streamoff>(offset))
                        stream.seekg(static_cast<std::streamoff>(offset));
                    stream.read(static_cast<char*>(data), length);
                    return stream.gcount();
                };
                const auto size = fs::file_size(path);
                if (!input || !size || !mz_zip_writer_add_read_buf_callback(&zip, name.c_str(), read, &input, size, nullptr, nullptr, 0, MZ_NO_COMPRESSION, nullptr, 0, nullptr, 0) || input.bad())
                    throw std::runtime_error("Cannot write cache entry");
                input.clear();
                if (input.tellg() != static_cast<std::streamoff>(size))
                    throw std::runtime_error("Incomplete cache entry");
            }

            /// Finalizes the central directory before publishing the file.
            void Finish()
            {
                if (!mz_zip_writer_finalize_archive(&zip))
                    throw std::runtime_error("Cannot finalize ZIP");
                file.close();
                if (!file)
                    throw std::runtime_error("Cannot close ZIP");
            }
        };

        /// Dialog callbacks can outlive the mod and must never retain its bindings.
        struct Selection
        {
            std::mutex Mutex;                 ///< Protects completion and path.
            std::condition_variable_any Wake; ///< Also wakes on shutdown.
            bool Ready = false;               ///< Includes cancellation.
            fs::path File;                    ///< Empty if dismissed.
        };
    }

    /// One serial transfer queue per upscaler.
    struct CachePresets::State
    {
        CacheFormat Format;                      ///< Cache owner rules.
        foundry::host::platform::Window* Window; ///< Borrowed until title shutdown.
        std::atomic_bool Busy = false;           ///< Guards against conflicting operations.
        std::atomic<float> Progress = -1;        ///< Fraction of entries processed.
        bool Importing = false;                  ///< Active or last action, title thread only.
        std::mutex Mutex;                        ///< Protects Status.
        std::string Status;                      ///< Current button text.
        std::jthread Worker;                     ///< Joins before any of the fields above are released.

        /// @param rules Cache contract.
        /// @param window File picker host.
        State(CacheFormat rules, foundry::host::platform::Window* window) :
            Format(std::move(rules)),
            Window(window)
        {
        }

        /// @param text New action caption.
        void Report(std::string text)
        {
            const std::lock_guard lock(Mutex);
            Status = std::move(text);
        }

        /// @param archive Selected file.
        /// @param stop Cancellation token.
        /// @return Result after validation and publication.
        std::string Read(const fs::path& archive, std::stop_token stop)
        {
            ZIPReader reader(archive);
            if (!reader.GetCount() || reader.GetCount() > 100000)
                return "INVALID PRESET";
            Staging stage(Format.Root);
            std::uint64_t budget = std::min<std::uint64_t>(fs::space(stage.Path).available, 64ull << 30);
            std::string profile;
            std::vector<fs::path> files;
            for (std::uint32_t i = 0; i < reader.GetCount(); ++i)
            {
                if (stop.stop_requested())
                    return "STOPPED";
                const auto path = reader.Path(i);
                const bool folder = reader.IsDirectory(i);
                const auto name = (folder ? path : path.parent_path()).string();
                if (name.empty() || name.size() > 128 || name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos ||
                    (!profile.empty() && profile != name) || !Format.Accepts(name))
                    return "WRONG PRESET";
                profile = name;
                if (folder)
                    continue;
                if (!IsCacheFile(path.filename(), Format.Extension))
                    return "INVALID ENTRY";
                const auto target = stage.Path / path.filename();
                auto remaining = std::min(budget, Format.MaxBytes);
                const auto before = remaining;
                reader.Extract(i, target, remaining);
                budget -= before - remaining;
                if (!Format.Validate(target, profile))
                    return "INVALID DATA";
                files.push_back(path.filename());
                Progress = float(i + 1) / reader.GetCount();
            }
            if (files.empty() || stop.stop_requested())
                return "EMPTY PRESET";
            const auto dest = Format.Root / profile;
            if (fs::is_symlink(fs::symlink_status(dest)))
                return "INVALID FOLDER";
            const auto marker = stage.Path / ".imported";
            if (!std::ofstream(marker))
                return "WRITE FAILED";
            if (!fs::exists(dest))
                fs::rename(stage.Path, dest);
            else
            {
                // The entire archive has passed validation. Merge only missing
                // entries and publish the marker last. Existing work wins.
                for (const auto& file : files)
                    if (!fs::exists(fs::symlink_status(dest / file)))
                        fs::rename(stage.Path / file, dest / file);
                if (!fs::exists(fs::symlink_status(dest / ".imported")))
                    fs::rename(marker, dest / ".imported");
            }
            return "IMPORTED";
        }

        /// @param profile Active recipe captured on the title thread.
        /// @param stop Cancellation token.
        /// @return Export result.
        std::string Write(const std::string& profile, std::stop_token stop)
        {
            const auto source = Format.Root / profile;
            if (!Format.Accepts(profile) || !fs::is_directory(fs::symlink_status(source)))
                return "EMPTY CACHE";
            std::vector<fs::path> files;
            for (const auto& item : fs::directory_iterator(source))
            {
                if (stop.stop_requested())
                    return "STOPPED";
                if (fs::is_regular_file(item.symlink_status()) && IsCacheFile(item.path().filename(), Format.Extension))
                    files.push_back(item.path());
            }
            if (files.empty())
                return "EMPTY CACHE";
            Staging stage(Format.Exports);
            const auto output = stage.Path / "cache.zip";
            Writer writer(output);
            std::size_t count = 0;
            for (const auto& file : files)
            {
                if (stop.stop_requested())
                    return "STOPPED";
                if (fs::file_size(file) > Format.MaxBytes || !Format.Validate(file, profile))
                    return "INVALID DATA";
                writer.Add(file, profile + "/" + file.filename().string());
                Progress = float(++count) / files.size();
            }
            writer.Finish();
            auto dest = Format.Exports / (profile + ".zip");
            for (unsigned i = 2; fs::exists(fs::symlink_status(dest)); ++i)
                dest = Format.Exports / std::format("{}-{}.zip", profile, i);
            fs::rename(output, dest);
            return "SAVED IN EXPORTS";
        }

        /// @param selection Selected archive or pending picker, null for export.
        void Start(std::shared_ptr<Selection> selection)
        {
            if (Busy || Format.Busy())
                return;
            Importing = bool(selection);
            const auto name = Format.Current();
            Busy = true;
            Report(Importing ? "SELECT ZIP" : "EXPORTING");
            try
            {
                Worker = std::jthread([this, selection, name](std::stop_token stop)
                {
                    try
                    {
                        if (selection)
                        {
                            std::unique_lock lock(selection->Mutex);
                            selection->Wake.wait(lock, stop, [&]
                            {
                                return selection->Ready;
                            });
                            auto path = std::move(selection->File);
                            lock.unlock();
                            Report("IMPORTING");
                            Report(path.empty() || stop.stop_requested() ? "" : Read(path, stop));
                        }
                        else
                            Report(Write(name, stop));
                    }
                    catch (const std::exception&)
                    {
                        Report("TRANSFER FAILED");
                    }
                    Progress = -1;
                    Busy = false;
                });
            }
            catch (const std::exception&)
            {
                Busy = false;
                Report("UNAVAILABLE");
            }
        }
    };

    CachePresets::CachePresets(CacheFormat rules, foundry::host::platform::Window* dialogWindow) :
        state(std::make_unique<State>(std::move(rules), dialogWindow))
    {
    }

    CachePresets::~CachePresets() = default;

    void CachePresets::Import(fs::path archive)
    {
        if (IsBusy() || state->Format.Busy())
            return;
        auto selection = std::make_shared<Selection>();
        if (!archive.empty())
        {
            selection->File = std::move(archive);
            selection->Ready = true;
        }
        else if (!state->Window || !state->Window->ChooseFile("Import cache preset", { { "Cache presets", "zip" } }, [selection](fs::path file)
        {
            const std::lock_guard lock(selection->Mutex);
            selection->File = std::move(file);
            selection->Ready = true;
            selection->Wake.notify_one();
        }))
        {
            state->Importing = true;
            state->Report("NO FILE PICKER");
            return;
        }
        state->Start(std::move(selection));
    }

    void CachePresets::Export()
    {
        state->Start(nullptr);
    }

    bool CachePresets::IsBusy() const
    {
        return state->Busy;
    }

    void CachePresets::Stop()
    {
        state->Worker.request_stop();
    }

    std::string CachePresets::GetStatus() const
    {
        const std::lock_guard lock(state->Mutex);
        return state->Status;
    }

    void CachePresets::Attach(OptionPage& page, int order)
    {
        AddControls(page, order, page);
    }

    void CachePresets::Attach(OptionPage& page, int order, OptionRow advanced)
    {
        auto* output = advanced.GetLinked();
        if (!output)
            throw std::invalid_argument("Expected an Advanced page");
#if defined(__ANDROID__) || (!defined(_WIN32) && !defined(__linux__))
        advanced.SetAvailable([]
        {
            return false;
        });
#endif
        AddControls(page, order, *output);
        page.Add(std::move(advanced), order + 3);
    }

    void CachePresets::AddControls(OptionPage& page, int order, OptionPage& output)
    {
        const auto idle = [this]
        {
            return !IsBusy() && !state->Format.Busy();
        };
        for (const bool importing : { true, false })
        {
            auto button = OptionRow::Custom(importing ? "IMPORT PRESET" : "EXPORT CACHE", [this, importing]
            {
                return state->Importing == importing ? GetStatus() : std::string();
            }, {}, [this, importing]
            {
                if (importing)
                    Import();
                else
                    Export();
                return true;
            });
            button.Progress = [this, importing]
            {
                return state->Importing == importing ? state->Progress.load() : -1.f;
            };
            button.SetAvailable(idle);
            (importing ? page : output).Add(std::move(button), order++);
        }
        auto list = std::make_shared<OptionPage>();
        list->Title = "PRESETS";
        list->Rows.push_back(OptionRow::Action("NO IMPORTED PRESETS", {}));
        list->Opened = [this, target = list.get(), idle]
        {
            target->Rows.clear();
            std::error_code error;
            std::vector<std::string> names;
            for (fs::directory_iterator it(state->Format.Root, error), end; !error && it != end; it.increment(error))
            {
                if (!fs::is_directory(it->symlink_status(error)))
                    continue;
                const auto name = it->path().filename().string();
                if (state->Format.Accepts(name) && fs::is_regular_file(it->path() / ".imported", error))
                    names.push_back(name);
                error.clear();
            }
            std::ranges::sort(names);
            for (const auto& name : names)
            {
                auto row = OptionRow::Custom(name, [this, name]
                {
                    return state->Format.Current() == name ? "ACTIVE" : "";
                }, {}, [this, name]
                {
                    state->Format.Apply(name);
                    return true;
                });
                row.SetAvailable(idle);
                target->Rows.push_back(std::move(row));
            }
            if (names.empty())
            {
                auto empty = OptionRow::Action("NO IMPORTED PRESETS", {});
                empty.SetAvailable([]
                {
                    return false;
                });
                target->Rows.push_back(std::move(empty));
            }
        };
        auto link = OptionRow::Link(list->Title, list);
        link.SetAvailable(idle);
        page.Add(std::move(link), order);
    }
}
