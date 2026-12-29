#include <foundry/platform/HTTPS.hpp>
#include <runner/platform/SharedLibrary.hpp>

#include <curl/curl.h>

#include <format>
#include <memory>
#include <stdexcept>

namespace foundry::platform
{
    namespace
    {
        /// Keeps the local browser usable on machines without libcurl.
        struct Client
        {
            runner::platform::SharedLibrary Library;                                                                           ///< Retains the system library through all requests.
            decltype(&curl_slist_append) Append = Library.FindFunction<decltype(&curl_slist_append)>("curl_slist_append");     ///< Adds a request header.
            decltype(&curl_slist_free_all) Free = Library.FindFunction<decltype(&curl_slist_free_all)>("curl_slist_free_all"); ///< Releases request headers.
            decltype(&curl_easy_init) Create = Library.FindFunction<decltype(&curl_easy_init)>("curl_easy_init");              ///< Allocates a transfer.
            decltype(&curl_easy_cleanup) Destroy = Library.FindFunction<decltype(&curl_easy_cleanup)>("curl_easy_cleanup");    ///< Releases a transfer.
            decltype(&curl_easy_setopt) Set = Library.FindFunction<decltype(&curl_easy_setopt)>("curl_easy_setopt");           ///< Applies options.
            decltype(&curl_easy_perform) Perform = Library.FindFunction<decltype(&curl_easy_perform)>("curl_easy_perform");    ///< Runs the transfer.
            decltype(&curl_easy_getinfo) Info = Library.FindFunction<decltype(&curl_easy_getinfo)>("curl_easy_getinfo");       ///< Reads the response status.
        };

        /// Acquires the system transport on first online use.
        ///
        /// @return Loaded transport or an exception when unavailable.
        Client Open()
        {
            auto library = runner::platform::SharedLibrary::Open("libcurl.so.4");
            if (library)
            {
                Client client = { std::move(*library) };
                if (client.Append && client.Free && client.Create && client.Destroy && client.Set && client.Perform && client.Info)
                    return client;
            }
            throw std::runtime_error("libcurl unavailable");
        }

        /// Body callback state including the active response status.
        struct Transfer
        {
            HTTPSRequest& Request; ///< Bounded destination.
            const Client& API;     ///< Dynamic entry points.
            CURL* Handle;          ///< Active request.
        };

        /// Skips error bodies, which must never enter an archive or listing.
        ///
        /// @param data Response chunk.
        /// @param size Element size, always one for libcurl.
        /// @param count Element count.
        /// @param opaque Borrowed transfer.
        /// @return Number consumed or zero to abort.
        std::size_t Receive(char* data, std::size_t size, std::size_t count, void* opaque)
        {
            auto& transfer = *static_cast<Transfer*>(opaque);
            long status = 0;
            if (transfer.API.Info(transfer.Handle, CURLINFO_RESPONSE_CODE, &status) != CURLE_OK || status != 200)
                return 0;
            return transfer.Request.Write(data, size * count) ? size * count : 0;
        }

        /// Interrupts a stalled transfer on shutdown.
        ///
        /// @param opaque Borrowed request.
        /// @return Nonzero when cancelled.
        int Progress(void* opaque, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
        {
            return static_cast<HTTPSRequest*>(opaque)->Stop.stop_requested();
        }
    }

    std::string HTTPSRequest::Get()
    {
        static const Client API = Open();
        std::unique_ptr<CURL, decltype(API.Destroy)> handle(API.Create(), API.Destroy);
        const auto url = "https://" + Host + Path;
        Transfer state = { *this, API, handle.get() };
        if (!handle || API.Set(handle.get(), CURLOPT_URL, url.c_str()) != CURLE_OK ||
            API.Set(handle.get(), CURLOPT_CONNECTTIMEOUT, 8L) != CURLE_OK ||
            API.Set(handle.get(), CURLOPT_LOW_SPEED_LIMIT, 1L) != CURLE_OK ||
            API.Set(handle.get(), CURLOPT_LOW_SPEED_TIME, 12L) != CURLE_OK ||
            API.Set(handle.get(), CURLOPT_NOSIGNAL, 1L) != CURLE_OK ||
            API.Set(handle.get(), CURLOPT_USERAGENT, "bFoundry/1") != CURLE_OK ||
            API.Set(handle.get(), CURLOPT_WRITEFUNCTION, Receive) != CURLE_OK ||
            API.Set(handle.get(), CURLOPT_WRITEDATA, &state) != CURLE_OK ||
            API.Set(handle.get(), CURLOPT_XFERINFOFUNCTION, Progress) != CURLE_OK ||
            API.Set(handle.get(), CURLOPT_XFERINFODATA, this) != CURLE_OK ||
            API.Set(handle.get(), CURLOPT_NOPROGRESS, 0L) != CURLE_OK)
            throw std::runtime_error("HTTPS unavailable");
        std::unique_ptr<curl_slist, decltype(API.Free)> headers(nullptr, API.Free);
        if (!Header.first.empty())
        {
            headers.reset(API.Append(nullptr, (Header.first + ": " + Header.second).c_str()));
            if (!headers || API.Set(handle.get(), CURLOPT_HTTPHEADER, headers.get()) != CURLE_OK)
                throw std::runtime_error("HTTPS header unavailable");
        }
        const auto result = API.Perform(handle.get());
        long status = 0;
        API.Info(handle.get(), CURLINFO_RESPONSE_CODE, &status);
        if (status >= 300 && status < 400)
        {
            char* next = nullptr;
            if (API.Info(handle.get(), CURLINFO_REDIRECT_URL, &next) == CURLE_OK && next)
                return next;
        }
        if (status && status != 200)
            throw std::runtime_error(std::format("HTTP {}", status));
        if (result != CURLE_OK || status != 200)
            throw std::runtime_error("HTTPS transfer failed");
        return {};
    }
}
