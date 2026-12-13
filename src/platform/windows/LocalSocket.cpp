#include <foundry/platform/LocalSocket.hpp>

#include <winsock2.h>
#include <ws2tcpip.h>

namespace foundry::platform
{
    LocalSocket::~LocalSocket()
    {
        if (handle != INVALID_SOCKET)
            closesocket(handle);
        if (started)
            WSACleanup();
    }

    bool LocalSocket::Listen(std::uint16_t port)
    {
        if (started || handle != INVALID_SOCKET)
            return false;
        WSADATA data = {};
        started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
        if (!started)
            return false;
        handle = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, nullptr, 0, WSA_FLAG_NO_HANDLE_INHERIT);
        sockaddr_in endpoint = {};
        endpoint.sin_family = AF_INET;
        endpoint.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        endpoint.sin_port = htons(port);
        const BOOL exclusive = TRUE;
        u_long enabled = 1;
        return handle != INVALID_SOCKET && ioctlsocket(handle, FIONBIO, &enabled) == 0 &&
               setsockopt(handle, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive), sizeof(exclusive)) == 0 &&
               bind(handle, reinterpret_cast<const sockaddr*>(&endpoint), sizeof(endpoint)) == 0 && listen(handle, 8) == 0;
    }

    bool LocalSocket::Accept(const LocalSocket& listener)
    {
        if (handle != INVALID_SOCKET)
            return false;
        handle = accept(listener.handle, nullptr, nullptr);
        u_long enabled = 1;
        return handle != INVALID_SOCKET && ioctlsocket(handle, FIONBIO, &enabled) == 0;
    }

    bool LocalSocket::Wait(bool writing, std::stop_token stop, std::chrono::steady_clock::time_point until) const
    {
        while (!stop.stop_requested() && std::chrono::steady_clock::now() < until)
        {
            WSAPOLLFD descriptor = { handle, static_cast<short>(writing ? POLLOUT : POLLIN), 0 };
            const int ready = WSAPoll(&descriptor, 1, 40);
            if (ready < 0)
                return false;
            if (ready > 0)
                return (descriptor.revents & descriptor.events) != 0;
        }
        return false;
    }

    std::size_t LocalSocket::Receive(std::span<char> bytes) const
    {
        const int count = recv(handle, bytes.data(), static_cast<int>(bytes.size()), 0);
        return count > 0 ? static_cast<std::size_t>(count) : 0;
    }

    std::size_t LocalSocket::Send(std::string_view bytes) const
    {
        const int count = send(handle, bytes.data(), static_cast<int>(bytes.size()), 0);
        return count > 0 ? static_cast<std::size_t>(count) : 0;
    }
}
