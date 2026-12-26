#include <foundry/platform/RunnerUpdate.hpp>

#include <SDL3/SDL.h>

#include <memory>

namespace foundry::platform
{
    bool OpenRunnerRelease(std::string_view url)
    {
        if (!url.starts_with("https://github.com/raonygamer/bRunner/releases/") || url.find_first_of("\r\n") != std::string_view::npos)
            return false;
        auto address = std::make_unique<std::string>(url);
        const auto open = [](void* data)
        {
            const std::unique_ptr<std::string> page(static_cast<std::string*>(data));
            SDL_OpenURL(page->c_str());
        };
        if (!SDL_RunOnMainThread(open, address.get(), false))
            return false;
        address.release();
        return true;
    }
}
