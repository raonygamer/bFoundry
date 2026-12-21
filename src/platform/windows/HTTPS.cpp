#include <foundry/platform/HTTPS.hpp>

#include <windows.h>
#include <winhttp.h>

#include <array>
#include <format>
#include <memory>
#include <stdexcept>

namespace foundry::platform
{
    std::string HTTPSRequest::Get()
    {
        using Handle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
        Handle session(WinHttpOpen(L"bFoundry/1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0), WinHttpCloseHandle);
        if (!session || !WinHttpSetTimeouts(session.get(), 8000, 8000, 12000, 12000))
            throw std::runtime_error("HTTPS unavailable");
        const std::wstring host(Host.begin(), Host.end());
        const std::wstring path(Path.begin(), Path.end());
        Handle connection(WinHttpConnect(session.get(), host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0), WinHttpCloseHandle);
        if (!connection)
            throw std::runtime_error("Cannot connect");
        Handle request(WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE | WINHTTP_FLAG_ESCAPE_DISABLE), WinHttpCloseHandle);
        const auto header = Header.first + ": " + Header.second;
        const std::wstring field(header.begin(), header.end());
        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        if (!request || !WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy)) ||
            !WinHttpSendRequest(request.get(), Header.first.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : field.c_str(), Header.first.empty() ? 0 : static_cast<DWORD>(field.size()), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
            !WinHttpReceiveResponse(request.get(), nullptr))
            throw std::runtime_error("HTTPS transfer failed");
        DWORD status = 0;
        DWORD size = sizeof(status);
        if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX))
            throw std::runtime_error("No HTTP status");
        if (status >= 300 && status < 400)
        {
            std::array<wchar_t, 8192> target;
            size = sizeof(target);
            if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, target.data(), &size, WINHTTP_NO_HEADER_INDEX) || !size)
                throw std::runtime_error("Invalid redirect");
            std::string url;
            for (const auto ch : std::wstring_view(target.data(), size / sizeof(wchar_t)))
            {
                if (ch > 127)
                    throw std::runtime_error("Invalid redirect");
                url += static_cast<char>(ch);
            }
            return url;
        }
        if (status != 200)
            throw std::runtime_error(std::format("HTTP {}", status));
        std::array<char, 65536> buffer;
        while (!Stop.stop_requested())
        {
            DWORD count = 0;
            if (!WinHttpReadData(request.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &count))
                break;
            if (!count)
                return {};
            if (!Write(buffer.data(), count))
                break;
        }
        throw std::runtime_error("HTTPS transfer interrupted");
    }
}
