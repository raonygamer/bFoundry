#include <foundry/platform/LocalSocket.hpp>

#include <arpa/inet.h>
#include <cerrno>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace foundry::platform
{
    LocalSocket::~LocalSocket()
    {
        if (handle >= 0)
            close(handle);
    }

    bool LocalSocket::Listen(std::uint16_t port)
    {
        if (handle >= 0)
            return false;
        handle = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, IPPROTO_TCP);
        sockaddr_in endpoint = {};
        endpoint.sin_family = AF_INET;
        endpoint.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        endpoint.sin_port = htons(port);
        const int reuse = 1;
        return handle >= 0 && setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == 0 &&
               bind(handle, reinterpret_cast<const sockaddr*>(&endpoint), sizeof(endpoint)) == 0 && listen(handle, 8) == 0;
    }

    bool LocalSocket::Accept(const LocalSocket& listener)
    {
        if (handle >= 0)
            return false;
        handle = accept4(listener.handle, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
        return handle >= 0;
    }

    bool LocalSocket::Wait(bool writing, std::stop_token stop, std::chrono::steady_clock::time_point until) const
    {
        while (!stop.stop_requested() && std::chrono::steady_clock::now() < until)
        {
            pollfd descriptor = { handle, static_cast<short>(writing ? POLLOUT : POLLIN), 0 };
            const int ready = poll(&descriptor, 1, 40);
            if (ready < 0 && errno != EINTR)
                return false;
            if (ready > 0)
                return (descriptor.revents & descriptor.events) != 0;
        }
        return false;
    }

    std::size_t LocalSocket::Receive(std::span<char> bytes) const
    {
        const auto count = recv(handle, bytes.data(), bytes.size(), 0);
        return count > 0 ? static_cast<std::size_t>(count) : 0;
    }

    std::size_t LocalSocket::Send(std::string_view bytes) const
    {
        const auto count = send(handle, bytes.data(), bytes.size(), MSG_NOSIGNAL);
        return count > 0 ? static_cast<std::size_t>(count) : 0;
    }
}
