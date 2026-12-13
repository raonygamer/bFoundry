#include <foundry/Logger.hpp>
#include <foundry/platform/LocalHTTP.hpp>
#include <foundry/platform/LocalSocket.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <format>
#include <optional>
#include <utility>

namespace foundry::platform
{
    namespace
    {
        using namespace std::chrono_literals;
        /// Monotonic deadlines for clients and shutdown.
        using Clock = std::chrono::steady_clock;
        constexpr std::size_t HeaderLimit = 4096; ///< Maximum header bytes.
        constexpr std::size_t BodyLimit = 8192;   ///< Largest accepted JSON command.

        /// @param code Status code.
        /// @return HTTP reason phrase.
        std::string_view Reason(int code)
        {
            switch (code)
            {
            case 200:
                return "OK";
            case 202:
                return "Accepted";
            case 401:
                return "Unauthorized";
            case 403:
                return "Forbidden";
            case 404:
                return "Not Found";
            case 409:
                return "Conflict";
            case 413:
                return "Content Too Large";
            case 503:
                return "Service Unavailable";
            default:
                return "Bad Request";
            }
        }

        /// @param header Complete HTTP headers including the request line.
        /// @param token Configured token.
        /// @param route Command following the version prefix.
        /// @param length Length of the JSON body in bytes.
        /// @return Zero on success or the refusal status.
        int Parse(std::string_view header, std::string_view token, std::string_view& route, std::size_t& length)
        {
            constexpr std::string_view Prefix = "POST /v1/";
            constexpr std::string_view Suffix = " HTTP/1.1";
            const auto split = header.find("\r\n");
            const auto request = header.substr(0, split);
            if (split == header.npos || !request.starts_with(Prefix) || !request.ends_with(Suffix) || request.size() <= Prefix.size() + Suffix.size())
                return 400;
            route = request.substr(Prefix.size(), request.size() - Prefix.size() - Suffix.size());
            bool authorized = false;
            bool json = false;
            bool sized = false;
            header.remove_prefix(split + 2);
            while (!header.empty())
            {
                const auto end = header.find("\r\n");
                const auto row = header.substr(0, end);
                header.remove_prefix(end == header.npos ? header.size() : end + 2);
                const auto colon = row.find(':');
                if (!colon || colon == row.npos)
                    return 400;
                std::string key(row.substr(0, colon));
                for (char& c : key)
                {
                    if (c <= ' ' || c > '~')
                        return 400;
                    if (c >= 'A' && c <= 'Z')
                        c = static_cast<char>(c + 'a' - 'A');
                }
                auto value = row.substr(colon + 1);
                while (value.starts_with(' ') || value.starts_with('\t')) value.remove_prefix(1);
                if (key == "content-length")
                {
                    const auto [next, ec] = std::from_chars(value.data(), value.data() + value.size(), length);
                    if (sized || ec != std::errc{} || next != value.data() + value.size())
                        return 400;
                    sized = true;
                }
                else if (key == "content-type")
                {
                    json = value.substr(0, value.find(';')) == "application/json";
                }
                else if (key == "authorization")
                {
                    if (authorized || !value.starts_with("Bearer ") || value.size() != token.size() + 7)
                        return 401;
                    unsigned difference = 0;
                    for (std::size_t i = 0; i < token.size(); ++i)
                    {
                        difference |= static_cast<unsigned>(value[i + 7] ^ token[i]);
                    }
                    if (difference != 0)
                        return 401;
                    authorized = true;
                }
                else if (key == "origin" || key == "transfer-encoding" || key == "upgrade")
                    return 403;
            }
            if (!authorized)
                return 401;
            if (!json || !sized)
                return 400;
            return length > BodyLimit ? 413 : 0;
        }

        /// @param client Accepted connection.
        /// @param stop Listener lifetime.
        /// @param token Configured token.
        /// @param handle Local request dispatcher.
        /// @return Response, or no value for a dropped connection.
        std::optional<HTTPReply> Receive(const LocalSocket& client, std::stop_token stop, std::string_view token, const std::function<HTTPReply(std::string_view, std::string_view)>& handle)
        {
            std::array<char, HeaderLimit + BodyLimit> bytes;
            std::size_t read = 0;
            std::size_t body = 0;
            std::size_t length = 0;
            std::string_view route;
            const auto until = Clock::now() + 500ms;
            while (client.Wait(false, stop, until))
            {
                const auto count = client.Receive(std::span(bytes).subspan(read));
                if (!count)
                    break;
                read += count;
                const std::string_view request(bytes.data(), read);
                if (!body)
                {
                    const auto end = request.find("\r\n\r\n");
                    if (end == request.npos)
                    {
                        if (read >= HeaderLimit)
                            return HTTPReply{ 413, {} };
                        continue;
                    }
                    body = end + 4;
                    if (body > HeaderLimit)
                        return HTTPReply{ 413, {} };
                    if (const int status = Parse(request.substr(0, end), token, route, length))
                    {
                        return HTTPReply{ status, {} };
                    }
                }
                if (read > body + length)
                    return HTTPReply{ 400, {} };
                if (read == body + length)
                    return handle(route, request.substr(body, length));
            }
            return {};
        }
    }

    void ServeLocalHTTP(std::stop_token stop, std::uint16_t port, std::string_view token, const std::function<HTTPReply(std::string_view, std::string_view)>& handle)
    {
        LocalSocket listener;
        if (!listener.Listen(port))
        {
            Logger::Warn("debug: HTTP unavailable on 127.0.0.1:{}", port);
            return;
        }
        Logger::Info("debug: HTTP listening on 127.0.0.1:{}", port);
        while (!stop.stop_requested())
        {
            if (!listener.Wait(false, stop, Clock::time_point::max()))
                break;
            LocalSocket client;
            if (!client.Accept(listener))
                continue;
            auto reply = Receive(client, stop, token, handle);
            if (!reply)
                continue;
            const auto reason = Reason(reply->Status);
            if (reply->Body.empty())
            {
                reply->Body = std::format(R"({{"error":"{}"}})", reason);
            }
            std::string response = std::format("HTTP/1.1 {} {}\r\nContent-Type: application/json\r\nContent-Length: {}\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n{}", reply->Status, reason, reply->Body.size(), reply->Body);
            std::size_t offset = 0;
            const auto until = Clock::now() + 1s;
            while (offset < response.size() && client.Wait(true, stop, until))
            {
                const auto sent = client.Send(std::string_view(response).substr(offset));
                if (!sent)
                    break;
                offset += sent;
            }
        }
    }
}
