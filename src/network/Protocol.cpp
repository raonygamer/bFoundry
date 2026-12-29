#include <foundry/network/detail/Protocol.hpp>

#include <foundry/network/Packet.hpp>

namespace foundry::network::detail
{
    std::array<std::uint8_t, Probe::Prefix> Probe::Encode(std::uint32_t marker) const noexcept
    {
        std::array<std::uint8_t, Prefix> bytes;
        auto stream = io::MemoryStream::Writable(bytes);
        Packet::Writer writer(stream);
        writer.Write(std::uint64_t(0));
        writer.Write(marker);
        writer.Write(Context.Value);
        writer.Write(Nonce);
        return bytes;
    }

    std::uint64_t Probe::Parse(std::span<const std::uint8_t> bytes, std::uint32_t marker, Identifier context) noexcept
    {
        io::MemoryStream stream(bytes);
        Packet::Reader reader(stream);
        std::uint64_t token, id, nonce;
        std::uint32_t kind;
        return reader.Read(token) && !token && reader.Read(kind) && kind == marker &&
                       reader.Read(id) && id == context.Value && reader.Read(nonce)
                   ? nonce
                   : 0;
    }

    std::array<std::uint8_t, Control::Size> Control::Encode() const noexcept
    {
        std::array<std::uint8_t, Size> buffer;
        auto stream = io::MemoryStream::Writable(buffer);
        Packet::Writer writer(stream);
        writer.Write(std::uint64_t(0));
        writer.Write(Version);
        writer.Write(Action);
        writer.Write(Protocols);
        writer.Write(Context.Value);
        writer.Write(Attempt);
        writer.Write(Token);
        return buffer;
    }

    std::optional<Control> Control::Parse(std::span<const std::uint8_t> bytes) noexcept
    {
        if (bytes.size() != Size)
            return {};
        io::MemoryStream stream(bytes);
        Packet::Reader reader(stream);
        std::uint64_t marker = 0;
        std::uint16_t version = 0;
        Control message;
        if (!reader.Read(marker) || marker || !reader.Read(version) || version != Version ||
            !reader.Read(message.Action) || message.Action < Command::Hello || message.Action > Command::Goodbye ||
            !reader.Read(message.Protocols) || !Supports(Transport::Both, message.Protocols) ||
            !reader.Read(message.Context.Value) || !message.Context || !reader.Read(message.Attempt) || !message.Attempt ||
            !reader.Read(message.Token) || (message.Action == Command::Hello) != (message.Token == 0))
            return {};
        return message;
    }

    bool FrameQueue::Push(std::span<const std::uint8_t> bytes)
    {
        if (bytes.size() < PacketView::HeaderSize || bytes.size() > MaxTCPPacket ||
            writing.size() + pending.size() + Prefix + bytes.size() > Limit)
            return false;
        const auto offset = pending.size();
        pending.resize(offset + Prefix + bytes.size());
        auto stream = io::MemoryStream::Writable(std::span(pending).subspan(offset));
        Packet::Writer writer(stream);
        return writer.Write(static_cast<std::uint32_t>(bytes.size())) && writer.WriteBytes(bytes);
    }

    std::span<const std::uint8_t> FrameQueue::Start() noexcept
    {
        if (!writing.empty() || pending.empty())
            return {};
        writing.swap(pending);
        return writing;
    }

    void FrameQueue::Finish() noexcept
    {
        writing.clear();
    }

    std::uint32_t FrameQueue::GetLength(std::span<const std::uint8_t> prefix) noexcept
    {
        io::MemoryStream stream(prefix);
        Packet::Reader reader(stream);
        std::uint32_t size = 0;
        if (prefix.size() != Prefix || !reader.Read(size) || size < PacketView::HeaderSize || size > MaxTCPPacket)
            return 0;
        return size;
    }
}
