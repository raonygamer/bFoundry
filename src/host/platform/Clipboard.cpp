#include <foundry/host/platform/Clipboard.hpp>

#include <foundry/host/platform/Window.hpp>

#include <SDL3/SDL.h>

#include <utility>

namespace foundry::host::platform
{
    Clipboard::Clipboard(std::string text, std::size_t limit) :
        value(std::move(text)),
        maximum(limit)
    {
    }

    std::shared_ptr<Clipboard> Clipboard::Copy(Window* window, std::string text)
    {
        if (text.empty() || text.find('\0') != text.npos)
            return {};
        return Queue(window, std::move(text), 0);
    }

    std::shared_ptr<Clipboard> Clipboard::Paste(Window* window, std::size_t limit)
    {
        if (!limit)
            return {};
        return Queue(window, {}, limit);
    }

    std::shared_ptr<Clipboard> Clipboard::Queue(Window* window, std::string text, std::size_t limit)
    {
        if (!window || !window->IsFocused())
            return {};
        auto request = std::shared_ptr<Clipboard>(new Clipboard(std::move(text), limit));
        {
            const std::lock_guard lock(window->textMutex);
            if (!window->clipboardRequest.expired())
                return {};
            window->clipboardRequest = request;
        }
        if (!window->RequestApply())
            return {};
        return request;
    }

    Clipboard::State Clipboard::GetState() const noexcept
    {
        return state.load(std::memory_order_acquire);
    }

    std::string_view Clipboard::GetText() const noexcept
    {
        if (GetState() != State::Done || !maximum)
            return {};
        return value;
    }

    void Clipboard::Apply(bool focused)
    {
        bool ok = false;
        if (focused && maximum)
        {
            const std::unique_ptr<char, decltype(&SDL_free)> text(SDL_GetClipboardText(), SDL_free);
            if (text && *text)
            {
                const std::string_view contents(text.get());
                if (contents.size() <= maximum)
                {
                    value.assign(contents);
                    ok = true;
                }
            }
        }
        else if (focused)
            ok = SDL_SetClipboardText(value.c_str());
        state.store(ok ? State::Done : State::Failed, std::memory_order_release);
    }

    void Window::ApplyClipboard(bool active)
    {
        std::shared_ptr<Clipboard> request;
        {
            const std::lock_guard lock(textMutex);
            request = clipboardRequest.lock();
            clipboardRequest.reset();
        }
        if (request)
            request->Apply(active);
    }
}
