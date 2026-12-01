#include "FlashService.hpp"
#include <blackout/FlashClip.hpp>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "game/Flash.hpp"
#include <cmath>
#include <windows.h>

namespace ui
{
    using namespace blackout::movie;
    FlashService& FlashService::instance()
    {
        static FlashService s_Service;
        return s_Service;
    }

    template <class T>
    bool FlashService::readField(std::uint32_t address, std::uint32_t offset, T& out) const
    {
        return address && address <= UINT32_MAX - offset && m_Core->readValue(address + offset, out);
    }

    unsigned FlashService::clipType(std::uint32_t clip) const
    {
        std::uint32_t flags;
        if (!readField(clip, offsetof(Clip, ValueFlags), flags) || !(flags & flash::s_ValueDefined))
            return 0;
        unsigned type = flags >> flash::s_TypeShift;
        return type >= flash::s_FirstClip && type <= flash::s_Movie ? type : 0;
    }

    bool FlashService::getTransform(std::uint32_t clip, blackout::ClipTransform* output) const
    {
        return output && clipType(clip) && readField(clip, offsetof(Clip, Transform), *output);
    }

    bool FlashService::getVisibility(std::uint32_t clip, bool* visible) const
    {
        std::uint32_t flags;
        if (!visible || !clipType(clip) || !readField(clip, offsetof(Clip, Flags), flags))
            return false;
        *visible = (flags & flash::s_ClipShown) != 0;
        return true;
    }

    template <class T>
    bool FlashService::writeField(std::uint32_t clip, std::uint32_t offset, const T& value) const
    {
        if (!clipType(clip) || clip > UINT32_MAX - offset || sizeof(T) > (1ull << 32) - (clip + offset))
            return false;
        SIZE_T count = 0;
        return WriteProcessMemory(GetCurrentProcess(), m_API->GuestBase + (clip + offset), &value, sizeof(value), &count) && count == sizeof(value);
    }

    bool FlashService::setPosition(std::uint32_t clip, float x, float y) const
    {
        const float position[]{ x, y };
        return std::isfinite(x) && std::isfinite(y) && writeField(clip, offsetof(Clip, Transform) + offsetof(blackout::ClipTransform, X), position);
    }

    bool FlashService::setVisibility(std::uint32_t clip, bool visible) const
    {
        std::uint32_t flags;
        if (!readField(clip, offsetof(Clip, Flags), flags))
            return false;
        return writeField(clip, offsetof(Clip, Flags), visible ? flags | flash::s_ClipShown : flags & ~flash::s_ClipShown);
    }

    std::uint32_t FlashService::findChildAtDepth(std::uint32_t parent, int depth) const
    {
        unsigned type = clipType(parent);
        if (type != flash::s_Sprite && type != flash::s_Movie)
            return 0;
        std::uint32_t data, list, head, child;
        if (!readField(parent, offsetof(Clip, Data), data) || data == flash::s_NoData ||
            !readField(data, offsetof(SpriteData, Children), list) || !readField(list, offsetof(ChildList, Head), head) ||
            !readField(head, offsetof(Clip, Next), child))
            return 0;
        for (unsigned count = 0; child && count < 0x10000; ++count)
        {
            std::uint32_t value;
            if (!readField(child, offsetof(Clip, Depth), value))
                break;
            if ((static_cast<std::int32_t>(value << 15) >> 15) == depth && clipType(child))
                return child;
            if (!readField(child, offsetof(Clip, Next), child))
                break;
        }
        return 0;
    }

    void FlashService::visitChildren(std::uint32_t parent, void* context, blackout::ClipVisitor visitor)
    {
        auto clip = blackout::GPointer<const Clip>(parent);
        if (!clip || !visitor)
            return;
        const auto type = clip->ValueFlags >> flash::s_TypeShift;
        if (!(clip->ValueFlags & flash::s_ValueDefined) || (type != flash::s_Movie && type != flash::s_Sprite) ||
            !clip->Data || clip->Data.address() == flash::s_NoData || !clip->Data->Children || !clip->Data->Children->Head)
            return;
        auto child = clip->Data->Children->Head->Next;
        for (unsigned count = 0; child && count < 4096; ++count, child = child->Next)
        {
            const auto flags = child->ValueFlags;
            const auto kind = flags >> flash::s_TypeShift;
            if ((flags & flash::s_ValueDefined) && kind >= flash::s_FirstClip && kind <= flash::s_Movie &&
                !visitor(context, child.address(), child->Name ? child->Name->Text : "", child->Transform))
                break;
        }
    }

    std::uint32_t FlashService::findChild(std::uint32_t parent, const char* name)
    {
        if (!name)
            return 0;
        struct Lookup
        {
            const char* Name;
            std::uint32_t Found;
        } lookup{ name, 0 };
        visitChildren(parent, &lookup, [](void* state, std::uint32_t child, const char* childName, const blackout::ClipTransform&)
        {
            auto& lookup = *static_cast<Lookup*>(state);
            if (_stricmp(childName, lookup.Name))
                return true;
            lookup.Found = child;
            return false;
        });
        return lookup.Found;
    }

    bool FlashService::publish(const blackout::ModAPI& api)
    {
        m_API = &api;
        m_Lease = api.acquireService(blackout::CoreService);
        m_Core = static_cast<const blackout::Core*>(m_Lease.Interface);
        static constexpr blackout::NativeUI s_UI{
            [](std::uint32_t clip, blackout::ClipTransform* out)
        {
            return instance().getTransform(clip, out);
        },
            [](std::uint32_t clip, bool* out)
        {
            return instance().getVisibility(clip, out);
        },
            [](std::uint32_t clip, float x, float y)
        {
            return instance().setPosition(clip, x, y);
        },
            [](std::uint32_t clip, bool visible)
        {
            return instance().setVisibility(clip, visible);
        },
            [](std::uint32_t parent, int depth)
        {
            return instance().findChildAtDepth(parent, depth);
        }, findChild, visitChildren
        };
        return m_Core && blackout::bindGuestMemory(api) && api.publishService(blackout::NativeUIService, &s_UI);
    }

    void FlashService::release()
    {
        if (m_Lease.Token)
            m_API->releaseService(m_Lease);
        m_Lease = {};
        m_Core = nullptr;
        m_API = nullptr;
    }
}
