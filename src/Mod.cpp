#include <blackout/Core.hpp>
#include <blackout/NativeUI.hpp>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cmath>
#include "game/flash.h"

namespace {
const blackout::Core* s_Core;
blackout::ServiceLease s_Lease{};
const blackout::ModAPI* s_API;

template<class T>
bool ReadField(std::uint32_t address, std::uint32_t offset, T& out) {
    return address && address <= UINT32_MAX - offset && s_Core->readValue(address + offset, out);
}

unsigned ClipType(std::uint32_t clip) {
    std::uint32_t flags;
    if (!ReadField(clip, flash::kValueFlags, flags) || !(flags & flash::kValueDefined)) return 0;
    unsigned type = flags >> flash::kTypeShift;
    return type >= flash::kFirstClip && type <= flash::kMovie ? type : 0;
}

bool GetTransform(std::uint32_t clip, blackout::ClipTransform* output) {
    return output && ClipType(clip) && ReadField(clip, flash::kClipMatrix, *output);
}

bool GetVisibility(std::uint32_t clip, bool* visible) {
    std::uint32_t flags;
    if (!visible || !ClipType(clip) || !ReadField(clip, flash::kClipFlags, flags)) return false;
    *visible = (flags & flash::kClipShown) != 0;
    return true;
}

template<class T>
bool WriteField(std::uint32_t clip, std::uint32_t offset, const T& value) {
    if (!ClipType(clip) || clip > UINT32_MAX - offset || sizeof(T) > (1ull << 32) - (clip + offset)) return false;
    SIZE_T count = 0;
    return WriteProcessMemory(GetCurrentProcess(), s_API->GuestBase + (clip + offset), &value, sizeof(value), &count)
        && count == sizeof(value);
}

bool SetPosition(std::uint32_t clip, float x, float y) {
    const float position[]{x, y};
    return std::isfinite(x) && std::isfinite(y) && WriteField(clip, flash::kClipX, position);
}

bool SetVisibility(std::uint32_t clip, bool visible) {
    std::uint32_t flags;
    if (!ReadField(clip, flash::kClipFlags, flags)) return false;
    return WriteField(clip, flash::kClipFlags, visible ? flags | flash::kClipShown : flags & ~flash::kClipShown);
}

std::uint32_t FindChildAtDepth(std::uint32_t parent, int depth) {
    unsigned type = ClipType(parent);
    if (type != flash::kSprite && type != flash::kMovie) return 0;
    std::uint32_t data, list, head, child;
    if (!ReadField(parent, flash::kClipData, data) || data == flash::kNoData ||
        !ReadField(data, flash::kDataChildren, list) || !ReadField(list, 0, head) ||
        !ReadField(head, flash::kClipNext, child)) return 0;
    for (unsigned count = 0; child && count < 0x10000; ++count) {
        std::uint32_t value;
        if (!ReadField(child, flash::kClipDepth, value)) break;
        if ((static_cast<std::int32_t>(value << 15) >> 15) == depth && ClipType(child)) return child;
        if (!ReadField(child, flash::kClipNext, child)) break;
    }
    return 0;
}

constexpr blackout::NativeUI s_UI{GetTransform, GetVisibility, SetPosition, SetVisibility, FindChildAtDepth};
}

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*) {
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api)) return false;
    s_API = api;
    s_Lease = api->AcquireService(blackout::CoreService);
    s_Core = static_cast<const blackout::Core*>(s_Lease.Interface);
    return s_Core && api->PublishService(api->Owner, blackout::NativeUIService, &s_UI);
}

BLACKOUT_EXPORT void BlackoutUnload() {
    if (s_Lease.Token) s_API->ReleaseService(s_Lease);
    s_Lease = {};
    s_Core = nullptr;
}
