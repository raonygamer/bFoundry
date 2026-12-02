#include "VAAPIStream.hpp"
#include <memory>

namespace
{
    using namespace decoders;

    std::int32_t identify(void* arg)
    {
        *static_cast<std::uint64_t*>(arg) = native::InterfaceID;
        return 0;
    }

    std::int32_t open(void* raw)
    {
        auto& args = *static_cast<native::OpenArgs*>(raw);
        auto stream = std::unique_ptr<VAAPIStream>(new (std::nothrow) VAAPIStream);
        if (!stream || !stream->open(args))
            return -1;
        args.Stream = reinterpret_cast<std::uintptr_t>(stream.release());
        return 0;
    }

    std::int32_t next(void* raw)
    {
        auto& args = *static_cast<native::FrameArgs*>(raw);
        args.Status = reinterpret_cast<VAAPIStream*>(args.Stream)->next(args);
        return 0;
    }

    std::int32_t seek(void* raw)
    {
        auto& args = *static_cast<native::SeekArgs*>(raw);
        return reinterpret_cast<VAAPIStream*>(args.Stream)->seek(args.Milliseconds) ? 0 : -1;
    }

    std::int32_t close(void* raw)
    {
        delete reinterpret_cast<VAAPIStream*>(*static_cast<std::uint64_t*>(raw));
        return 0;
    }
}

using UnixHandler = std::int32_t (*)(void*);
extern "C" __attribute__((visibility("default"))) const UnixHandler __wine_unix_call_funcs[] = {
    identify, open, next, seek, close
};
