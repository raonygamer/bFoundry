#include "SubtitlePlayback.hpp"
#include <blackout/Context.hpp>

namespace subtitles
{
    SubtitlePlayback& SubtitlePlayback::instance()
    {
        static SubtitlePlayback s_Playback;
        return s_Playback;
    }

    const SubtitleLibrary& SubtitlePlayback::library()
    {
        if (!m_Library)
            m_Library.emplace(*m_API, m_Directory);
        return *m_Library;
    }

    void SubtitlePlayback::start(blackout::GPointer<SpeechBank> bank, blackout::GPointer<SpeechEntry> entry, std::uint32_t voice, bool shared)
    {
        auto& channel = m_Channels[shared];
        channel = {};
        auto game = *retail::Game::Current;
        auto world = *retail::World::Current;
        if (!bank || !entry || !voice || !game || !world || !bank->Entries || entry < bank->Entries)
            return;
        auto distance = entry.address() - bank->Entries.address();
        if (distance % sizeof(SpeechEntry))
            return;
        auto index = distance / sizeof(SpeechEntry);
        if (index >= bank->Count)
            return;
        if (!shared && (game->Level >= SubtitleLibrary::SharedBank || *SpeechBank::MissionBankSelection > 1))
            return;
        auto clip = library().find(shared ? SubtitleLibrary::SharedBank : game->Level, index);
        if (clip)
            channel = { voice, world, game->Level, world->Time, clip };
    }

    void SubtitlePlayback::mission(const X86Context& cpu)
    {
        blackout::GPointer<MissionSpeech> speech(cpu.ebx);
        if (speech && speech->Slot)
            start(speech->Bank, speech->Slot->Entry, cpu.eax, false);
    }

    void SubtitlePlayback::enemy(const X86Context& cpu)
    {
        blackout::GPointer<EnemySpeech> speech(cpu.ebp);
        if (speech)
            start(speech->Bank, speech->Entry, cpu.eax, true);
    }

    void SubtitlePlayback::stop(std::uint32_t voice)
    {
        for (auto& channel : m_Channels)
            if (channel.Voice == voice)
                channel = {};
    }

    std::array<Caption, 2> SubtitlePlayback::current()
    {
        library();
        std::array<Caption, 2> captions{};
        auto game = *retail::Game::Current;
        auto world = *retail::World::Current;
        for (std::size_t i = 0; i < m_Channels.size(); ++i)
        {
            auto& channel = m_Channels[i];
            if (!channel.ActiveClip)
                continue;
            if (!game || !world || world != channel.World || game->Level != channel.Level || game->inFrontend())
            {
                channel = {};
                continue;
            }
            auto& clip = *channel.ActiveClip;
            int elapsed = static_cast<int>((world->Time - channel.Start) * 1000);
            if (elapsed < 0 || clip.Cues.empty() || elapsed >= clip.Cues.back().End)
            {
                channel = {};
                continue;
            }
            for (const auto& cue : clip.Cues)
            {
                if (elapsed >= cue.Start && elapsed < cue.End)
                {
                    captions[i] = { &cue, &clip.Speaker, elapsed };
                    break;
                }
            }
        }
        return captions;
    }

    bool SubtitlePlayback::publish(const blackout::ModAPI& api, const char* directory)
    {
        if (!blackout::bindGuestMemory(api))
            return false;
        m_API = &api;
        m_Directory = std::filesystem::u8path(directory);
        static constexpr Provider s_Provider{
            []
        {
            return instance().current();
        },
            [](X86Context& cpu, std::uint8_t*)
        {
            instance().mission(cpu);
        },
            [](X86Context& cpu, std::uint8_t*)
        {
            instance().enemy(cpu);
        },
            [](X86Context& cpu, std::uint8_t*)
        {
            blackout::GPointer<StopVoiceFrame> frame(cpu.esp);
            if (frame)
                instance().stop(frame->Voice);
        }
        };
        return api.publishService("hud.subtitles.1", &s_Provider);
    }
}
