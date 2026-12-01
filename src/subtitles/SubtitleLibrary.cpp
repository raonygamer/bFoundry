#include "SubtitleLibrary.hpp"
#include "json.hpp"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace subtitles
{
    namespace
    {
        // The original small HUD font has ASCII punctuation.
        std::string hudText(std::string text)
        {
            for (const auto& [from, to] : { std::pair{ "’", "'" }, { "—", "-" }, { "…", "..." } })
            {
                size_t pos;
                while ((pos = text.find(from)) != std::string::npos) text.replace(pos, std::strlen(from), to);
            }
            return text;
        }

        std::string speakerLabel(const nlohmann::json& item)
        {
            for (const char* key : { "speaker", "speaker_callsign" })
            {
                auto field = item.find(key);
                if (field == item.end() || !field->is_string())
                    continue;
                const auto& value = field->get_ref<const std::string&>();
                if (value.find_first_not_of(" \t\r\n") != std::string::npos)
                    return hudText(value);
            }
            return {};
        }

    }

    SubtitleLibrary::SubtitleLibrary(const blackout::ModAPI& api, const std::filesystem::path& directory)
    {
        try
        {
            std::ifstream file(directory / "assets" / "subtitles.en_US.json", std::ios::binary);
            auto pack = nlohmann::json::parse(file);
            if (pack.at("format") != "black-subtitles" || pack.at("version") != 1)
                throw std::runtime_error("unsupported subtitle format");
            for (unsigned i = 0; i <= SharedBank; ++i)
            {
                char path[64];
                std::snprintf(path, sizeof(path), "/levels/level_%02u/spch_EN.bks", i);
                const auto& groups = pack.at("banks");
                const char* key = i == SharedBank ? "/levels/global/Speech.bks" : path;
                if (!groups.contains(key))
                    continue;
                for (const auto& item : groups.at(key).at("clips"))
                {
                    Clip clip{ speakerLabel(item), {} };
                    for (const auto& data : item.at("tracks").at("en").at("cues"))
                    {
                        Cue cue{ data.at("start_ms"), data.at("end_ms"), {} };
                        for (const auto& w : data.at("words"))
                            cue.Words.push_back({ w.at("start_ms"), w.at("end_ms"), hudText(w.at("text")) });
                        if (cue.Words.empty())
                        {
                            std::istringstream text(hudText(data.at("text")));
                            for (std::string word; text >> word;) cue.Words.push_back({ -1, -1, word });
                        }
                        clip.Cues.push_back(std::move(cue));
                    }
                    m_Banks[i].push_back(std::move(clip));
                }
            }
        }
        catch (const std::exception& e)
        {
            api.log(e.what());
            m_Banks = {};
        }
    }

    const Clip* SubtitleLibrary::find(unsigned bank, unsigned index) const
    {
        if (bank >= m_Banks.size() || index >= m_Banks[bank].size())
            return nullptr;
        return &m_Banks[bank][index];
    }
}
