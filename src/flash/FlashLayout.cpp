#include "flash/FlashLayout.hpp"

#include <algorithm>
#include <cctype>

namespace blackout::flash
{
    namespace
    {
        // Bounds the walks over a list in case the game's is broken.
        constexpr std::uint32_t s_MostChildren = 4096;

        bool sameName(std::string_view left, std::string_view right) noexcept
        {
            return std::ranges::equal(left, right, [](char a, char b)
            {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            });
        }
    }

    Clip* Clip::childAtDepth(std::int32_t wanted) const noexcept
    {
        Clip* child = firstChild();
        for (std::uint32_t count = 0; child && count < s_MostChildren; ++count, child = pointee(child->Next))
        {
            if (child->depth() == wanted)
            {
                return child->type() == ClipType::None ? nullptr : child;
            }
        }
        return nullptr;
    }

    Clip* Clip::child(std::string_view wanted) const noexcept
    {
        Clip* child = firstChild();
        for (std::uint32_t count = 0; child && count < s_MostChildren; ++count, child = pointee(child->Next))
        {
            if (child->type() != ClipType::None && sameName(child->name(), wanted))
            {
                return child;
            }
        }
        return nullptr;
    }

    Player* Player::current() noexcept
    {
        return pointee(bjit::load<bjit::Pointer32<Player>>(CurrentPlayer));
    }

    bool Player::ready() noexcept
    {
        return bjit::load<std::uint32_t>(PlayerReady) == 1;
    }

    Clip* Player::level(std::int32_t wanted) const noexcept
    {
        const bjit::Pointer32<Clip>* first = pointee(Levels);
        Clip* movie = first ? pointee(*first) : nullptr;
        for (std::uint32_t count = 0; movie && count < s_MostChildren; ++count, movie = pointee(movie->Next))
        {
            if (movie->depth() == wanted)
            {
                return movie->type() == ClipType::Movie ? movie : nullptr;
            }
        }
        return nullptr;
    }
}
