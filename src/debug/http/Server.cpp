#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/Title.hpp>
#include <foundry/debug/http/Command.hpp>
#include <foundry/debug/http/Server.hpp>
#include <foundry/platform/LocalHTTP.hpp>

#include <runner/platform/ThreadName.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <future>
#include <mutex>
#include <thread>

namespace foundry::debug::http
{
    namespace
    {
        using namespace std::chrono_literals;

        /// @param value Command result or structured error.
        /// @return UTF-8 JSON, replacing malformed characters from guest names.
        platform::HTTPReply Reply(const JSON& value)
        {
            return { value.contains("error") ? 409 : 200, value.dump(-1, ' ', false, JSON::error_handler_t::replace) };
        }

        /// @param body Route payload.
        /// @return A bounded argument object, or a discarded JSON value.
        JSON Parse(std::string_view body)
        {
            int depth = 0;
            bool quoted = false;
            bool escaped = false;
            for (char c : body)
            {
                if (escaped)
                    escaped = false;
                else if (c == '"')
                    quoted = !quoted;
                else if (quoted)
                    escaped = c == '\\';
                else if ((c == '{' || c == '[') && ++depth > 6)
                    return nullptr;
                else if (c == '}' || c == ']')
                    --depth;
            }
            return JSON::parse(body, nullptr, false);
        }

        /// One pending title operation. No connection storage is borrowed by the game.
        struct Job
        {
            Command Action;          ///< Parsed request.
            std::promise<JSON> Done; ///< Completion without a wait on the title.
        };
    }

    /// A single consumer owns the listener. Only title work enters the frame mailbox.
    struct Server::State
    {
        Runtime& Owner;                  ///< Borrowed runtime.
        bool Writable;                   ///< Explicit launch grant.
        std::mutex Mailbox;              ///< Guards ownership transfer and cancellation only.
        std::unique_ptr<Job> Pending;    ///< Empty until a title command arrives.
        std::atomic<bool> Ready = false; ///< Skip mailbox locking on idle frames.
        std::jthread Worker;             ///< Joined before the mailbox and owner are released.

        /// @param runtime Lifetime owner.
        /// @param writable Whether changing state is permitted.
        State(Runtime& runtime, bool writable) :
            Owner(runtime),
            Writable(writable)
        {
        }

        /// Runs at most one command at a game frame boundary, with no socket work or waits.
        void Frame()
        {
            if (!Ready.load(std::memory_order_acquire))
                return;
            std::unique_ptr<Job> request;
            {
                std::unique_lock lock(Mailbox, std::try_to_lock);
                if (!lock)
                    return;
                request = std::move(Pending);
                Ready.store(false, std::memory_order_relaxed);
            }
            if (request)
            {
                try
                {
                    request->Done.set_value(request->Action.Title());
                }
                catch (const TitleCallEnded&)
                {
                    request->Done.set_value({ { "error", "title call ended" } });
                    throw;
                }
                catch (const std::exception&)
                {
                    request->Done.set_exception(std::current_exception());
                }
            }
        }

        /// @param route Versioned command.
        /// @param body JSON payload.
        /// @return Response with a clear distinction between cancellation and dispatch.
        platform::HTTPReply Handle(std::string_view route, std::string_view body)
        {
            try
            {
                Command action = { Owner, std::string(route), Parse(body) };
                if (!action.Arguments.is_object())
                    return { 400, {} };
                if (!Writable && !action.ReadOnly())
                    return { 403, {} };
                if (!action.OnTitle())
                {
                    auto result = action.Host();
                    if (route == "status")
                        result["write"] = Writable;
                    return Reply(result);
                }
                auto job = std::make_unique<Job>(std::move(action), std::promise<JSON>{});
                auto answer = job->Done.get_future();
                {
                    std::scoped_lock lock(Mailbox);
                    Pending = std::move(job);
                    Ready.store(true, std::memory_order_release);
                }
                if (answer.wait_for(300ms) == std::future_status::ready)
                {
                    return Reply(answer.get());
                }
                // The listener handles one request at a time. A nonempty slot
                // still belongs to this request and can be cancelled safely.
                std::scoped_lock lock(Mailbox);
                if (Pending)
                {
                    Pending.reset();
                    Ready.store(false, std::memory_order_relaxed);
                    return { 503, R"({"error":"title unavailable, command cancelled"})" };
                }
                return { 202, R"({"pending":true,"message":"already dispatched, inspect state before retrying"})" };
            }
            catch (const std::exception&)
            {
                return { 400, R"({"error":"invalid command or arguments"})" };
            }
        }
    };

    Server::Server(Runtime& owner, std::uint16_t port, bool writable)
    {
        const char* raw = std::getenv("BRUNNER_DEBUG_TOKEN");
        const std::string token = raw ? raw : "";
        if (token.size() < 32 || token.size() > 256 || !std::ranges::all_of(token, [](unsigned char c)
        {
            return c > 32 && c < 127;
        }))
        {
            Logger::Warn("debug: HTTP disabled, BRUNNER_DEBUG_TOKEN requires 32 to 256 printable non-space ASCII characters");
            return;
        }
        state = std::make_unique<State>(owner, writable);
        owner.GetFrameEnd().Add("local debug commands", [this]
        {
            state->Frame();
        });
        state->Worker = std::jthread([session = state.get(), port, token](std::stop_token stop)
        {
            runner::platform::NameThisThread("Debug HTTP");
            platform::ServeLocalHTTP(stop, port, token, [session](std::string_view route, std::string_view body)
            {
                return session->Handle(route, body);
            });
        });
    }

    Server::~Server() = default;
}
