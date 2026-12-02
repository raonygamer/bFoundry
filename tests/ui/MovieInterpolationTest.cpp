#include "MovieInterpolation.hpp"
#include "ClipViewport.hpp"
#include <cmath>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace
{
    const blackout::ClipMotion* s_Motion{};

    class Movie
    {
    public:
        Movie()
        {
            m_API.Size = sizeof(m_API);
            m_API.Version = blackout::APIVersion;
            m_API.GuestBase = m_Memory.data();
            m_API.PublishService = [](void*, const char* name, const void* provider)
            {
                if (std::strcmp(name, blackout::ClipMotionService) == 0)
                    s_Motion = static_cast<const blackout::ClipMotion*>(provider);
                return true;
            };
            if (!blackout::bindGuestMemory(m_API) || !ui::MovieInterpolation::publish(m_API) || !s_Motion)
                throw std::runtime_error("Could not bind the draw service");
            m_Clip = std::construct_at(reinterpret_cast<blackout::movie::Clip*>(m_Memory.data() + s_ClipAddress));
            m_Clip->Flags = blackout::movie::ShownFlag;
        }

        void attachTimeline()
        {
            using namespace blackout::movie;
            auto parent = objectAt<Clip>(320);
            auto data = objectAt<SpriteData>(512);
            auto character = objectAt<SpriteCharacter>(640);
            auto list = objectAt<ChildList>(768);
            auto head = objectAt<Clip>(896);
            parent->ValueFlags = MovieType << 25 | 0x10;
            parent->Flags = ShownFlag;
            parent->Data = data;
            data->Character = character;
            character->Count = 3;
            data->Flags = PlayingFlag;
            data->Children = list;
            list->Head = head;
            head->Next = ClipHandle(s_ClipAddress);
            m_Clip->Parent = parent;
            m_Root = parent.address();
        }

        void frame(unsigned frame)
        {
            blackout::movie::ClipHandle(m_Root)->Data->Frame = frame;
        }

        blackout::movie::ClipHandle row() const
        {
            return blackout::movie::ClipHandle(s_ClipAddress);
        }

        void checkCaption(ui::ClipViewport& window, unsigned tick, unsigned remainder, float motion, float content, float expectedMotion)
        {
            window.place(row(), { -100.f, 100.f }, content);
            m_Clip->Transform.X = motion + content;
            s_Motion->begin({ m_Root, 0, tick, 32, remainder, [](std::uint32_t)
            {
                return false;
            } },
                            true);
            const auto rendered = m_Clip->Transform.X;
            s_Motion->end();
            if (std::abs(rendered - expectedMotion - content) > .0001f || m_Clip->Transform.X != motion + content)
                throw std::runtime_error("A changed caption must keep its alignment throughout the slide");
        }

        void setVisible(bool visible)
        {
            blackout::movie::showClip(blackout::movie::ClipHandle(s_ClipAddress), visible);
        }

        void check(std::uint32_t tick, std::uint32_t remainder, float live, float expected, bool enabled = true, int expectedVisibility = -1)
        {
            m_Clip->Transform.Y = live;
            s_Motion->begin({ m_Root, 0, tick, 32, remainder, [](std::uint32_t)
            {
                return false;
            } },
                            enabled);
            const float rendered = m_Clip->Transform.Y;
            const bool shown = (m_Clip->Flags & blackout::movie::ShownFlag) != 0;
            s_Motion->end();
            if (expectedVisibility >= 0 && shown != static_cast<bool>(expectedVisibility))
                throw std::runtime_error("Viewport culled a different pose from the one drawn");
            if (std::abs(rendered - expected) > .0001f || m_Clip->Transform.Y != live)
            {
                std::cerr << "Tick " << tick << " + " << remainder << " ms, expected " << expected << ", drew " << rendered << ", restored " << m_Clip->Transform.Y << '\n';
                throw std::runtime_error("Incorrect clip pose");
            }
        }

    private:
        static constexpr std::uint32_t s_ClipAddress = 128;

        template <class T>
        blackout::GPointer<T> objectAt(std::uint32_t address)
        {
            std::construct_at(reinterpret_cast<T*>(m_Memory.data() + address));
            return blackout::GPointer<T>(address);
        }

        std::uint32_t m_Root{ s_ClipAddress };
        alignas(blackout::movie::Clip) std::array<std::uint8_t, 1024> m_Memory{};
        blackout::ModAPI m_API{};
        blackout::movie::Clip* m_Clip{};
    };
}

int main()
{
    Movie movie;
    movie.check(32, 0, 0, 0);
    movie.check(64, 0, 0, 0);
    movie.check(64, 8, 16, 0);
    movie.check(64, 16, 8, 0);
    movie.check(64, 24, 8, 0);
    movie.check(96, 0, 24, 0);
    movie.check(96, 4, 24, 8);
    movie.check(96, 8, 24, 16);
    movie.check(96, 12, 24, 12);
    movie.check(96, 16, 24, 8);
    movie.check(96, 24, 24, 16);
    movie.check(128, 0, 32, 24);
    movie.check(128, 16, 32, 28);
    movie.check(192, 0, 48, 40);
    movie.check(192, 16, 48, 44);
    movie.setVisible(false);
    movie.check(192, 24, 48, 48);
    movie.setVisible(true);
    movie.check(224, 0, -40, -40);
    movie.check(224, 8, -20, -40);
    movie.check(256, 0, -20, -40);
    movie.check(256, 4, -20, -30);
    movie.check(256, 8, -20, -20);
    movie.check(256, 16, 50, 50, false);
    movie.check(256, 24, 60, 60);
    movie.attachTimeline();
    movie.frame(1);
    movie.check(288, 0, 10, 10);
    movie.frame(2);
    movie.check(320, 0, 20, 10);
    movie.check(320, 16, 20, 15);
    movie.frame(0);
    movie.check(352, 0, 30, 20);
    movie.check(352, 16, 30, 25);
    movie.frame(1);
    movie.check(384, 16, 40, 35);
    movie.frame(2);
    movie.check(416, 16, 50, 45);
    movie.frame(0);
    movie.check(448, 16, 0, 55);
    ui::ClipViewport window;
    window.bind(movie.row()->Parent);
    window.place(movie.row(), { 0.f, 20.f });
    movie.check(480, 0, -10, -10, false);
    movie.setVisible(false);
    movie.check(512, 0, -10, -10, true, 0);
    movie.setVisible(true);
    movie.check(544, 0, 10, -10, true, 0);
    movie.check(544, 16, 10, 0, true, 1);
    movie.setVisible(false);
    movie.check(576, 0, 30, 10, true, 1);
    if (movie.row()->Flags & blackout::movie::ShownFlag)
        throw std::runtime_error("Draw leaked viewport visibility back into the simulation");
    movie.check(576, 16, 30, 20, true, 1);
    movie.check(576, 24, 30, 25, true, 0);
    movie.check(608, 0, 10, 10, true, 0);
    movie.check(608, 0, 10, 10, false);
    movie.setVisible(true);
    movie.checkCaption(window, 640, 0, 80, 120, 80);
    movie.checkCaption(window, 672, 0, 40, 120, 80);
    movie.checkCaption(window, 672, 16, 40, 15, 60);
    movie.checkCaption(window, 672, 24, 40, 180, 50);
    movie.checkCaption(window, 704, 0, 0, 180, 40);
}
