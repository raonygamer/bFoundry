#pragma once

#include <cstdint>
#include <foundry/Export.hpp>
#include <memory>

namespace foundry
{
    class Runtime;
}

namespace foundry::debug::http
{
    /// Explicitly enabled, authenticated loopback access to the debugger.
    class FOUNDRY_API Server
    {
    public:
        /// @param owner Runtime that outlives the listener and title queue.
        /// @param port Loopback TCP port.
        /// @param writable Allow client control of execution and title tools.
        Server(Runtime& owner, std::uint16_t port, bool writable);
        /// Stops accepting requests before the runtime destroys its services.
        ~Server();
        Server(const Server&) = delete;
        Server& operator=(const Server&) = delete;

    private:
        struct State;
        std::unique_ptr<State> state; ///< Transport, mailbox and worker.
    };
}
