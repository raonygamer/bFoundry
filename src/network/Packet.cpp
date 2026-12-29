#include <foundry/network/Packet.hpp>

namespace foundry::network
{
    std::optional<PacketView> PacketView::Parse(std::span<const std::uint8_t> bytes) noexcept
    {
        io::MemoryStream stream(bytes);
        Packet::Reader reader(stream);
        PacketView packet = { {}, 0, bytes };
        if (!reader.Read(packet.Type.Value) || !reader.Read(packet.Version) || !packet.Type || !packet.Version)
            return {};
        return packet;
    }

    bool Packet::Write(Writer& writer) const
    {
        const auto type = GetType();
        const auto version = GetVersion();
        return type && version && writer.Write(type.Value) && writer.Write(version) && WritePayload(writer) && writer.IsValid();
    }

    bool Packet::Read(const PacketView& packet)
    {
        if (packet.Type != GetType() || packet.Version != GetVersion() || packet.Bytes.size() < PacketView::HeaderSize)
            return false;
        io::MemoryStream stream(packet.GetPayload());
        Reader reader(stream);
        return ReadPayload(reader) && reader.IsValid() && !reader.GetRemaining();
    }
}
