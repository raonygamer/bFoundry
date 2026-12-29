#pragma once

#include "SecureChannel.hpp"

#include <foundry/network/detail/Protocol.hpp>

#include <asio/post.hpp>
#include <asio/read.hpp>
#include <asio/write.hpp>

#include <type_traits>
#include <utility>

namespace foundry::network::detail
{
    /// Buffers and record state for one reliable socket. Completion callbacks
    /// retain the peer until the pending operation finishes or is cancelled.
    struct Stream
    {
        asio::ip::tcp::socket Socket;                        ///< One connection.
        std::unique_ptr<SecureChannel> Cipher;               ///< Null for an unprotected context.
        std::array<std::uint8_t, FrameQueue::Prefix> Prefix; ///< Next message size.
        std::vector<std::uint8_t> Input;                     ///< Reused across complete frames.
        FrameQueue Output;                                   ///< Bounded double buffer.

        /// @param socket Connected or connecting stream.
        explicit Stream(asio::ip::tcp::socket socket) :
            Socket(std::move(socket))
        {
        }

        /// @tparam Complete Completion retaining this stream's owner.
        /// @param complete Invoked on the context reactor after authentication or failure.
        template <typename Complete>
        void Authenticate(Complete complete)
        {
            const auto progress = Cipher->Advance();
            if (progress == Progress::Read || progress == Progress::Write)
            {
                Socket.async_wait(Interest(progress), [this, complete](asio::error_code error)
                {
                    if (error || !Socket.is_open())
                        complete(false);
                    else
                        Authenticate(complete);
                });
                return;
            }
            complete(progress == Progress::Done);
        }

        /// @tparam Complete Completion retaining this stream's owner.
        /// @param bytes Mutable space for a prefix or body.
        /// @param complete Invoked when all bytes arrive or the socket fails.
        template <typename Complete>
        void Read(std::span<std::uint8_t> bytes, Complete complete)
        {
            if (Cipher)
                Transfer(bytes, complete);
            else
                asio::async_read(Socket, asio::buffer(bytes.data(), bytes.size()), complete);
        }

        /// @tparam Complete Completion retaining this stream's owner.
        /// @param bytes Stable frame queue batch.
        /// @param complete Invoked when all bytes leave the queue or the socket fails.
        template <typename Complete>
        void Write(std::span<const std::uint8_t> bytes, Complete complete)
        {
            if (Cipher)
                Transfer(bytes, complete);
            else
                asio::async_write(Socket, asio::buffer(bytes.data(), bytes.size()), complete);
        }

    private:
        /// @param progress Required socket readiness.
        /// @return Asio wait type.
        static asio::socket_base::wait_type Interest(Progress progress)
        {
            return progress == Progress::Read ? asio::socket_base::wait_read : asio::socket_base::wait_write;
        }

        /// One provider call per reactor completion. Even entirely buffered reads
        /// yield before dispatch to preserve the per-frame completion budget.
        /// @tparam Byte Read destination or const write source.
        /// @tparam Complete Completion retaining this stream's owner.
        /// @param bytes Remainder of the transfer. Retries use the identical buffer.
        /// @param complete Continuation after the full frame or terminal error.
        template <typename Byte, typename Complete>
        void Transfer(std::span<Byte> bytes, Complete complete)
        {
            const auto [progress, count] = [&]()
            {
                if constexpr (std::is_const_v<Byte>)
                    return Cipher->Write(bytes);
                else
                    return Cipher->Read(bytes);
            }();
            if (progress == Progress::Read || progress == Progress::Write)
            {
                Socket.async_wait(Interest(progress), [this, bytes, complete](asio::error_code error)
                {
                    if (error || !Socket.is_open())
                        complete(asio::error::operation_aborted, 0);
                    else
                        Transfer(bytes, complete);
                });
                return;
            }
            asio::post(Socket.get_executor(), [this, bytes, count, progress, complete]
            {
                if (!Socket.is_open() || progress != Progress::Done || !count)
                    complete(asio::error::connection_aborted, 0);
                else if (count == bytes.size())
                    complete(asio::error_code(), count);
                else
                    Transfer(bytes.subspan(count), complete);
            });
        }
    };
}
