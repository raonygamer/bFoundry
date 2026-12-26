#include <foundry/network/Packet.hpp>
#include <runner/tests/Suite.hpp>

#include <limits>
#include <stdexcept>

namespace
{
    using namespace foundry::io;
    using namespace foundry::network;

    /// Example mod-defined packet with a bounded string and a fixed-size field.
    struct Chat final : PacketOf<Chat, 2>
    {
        static constexpr std::string_view Name = "example:player_state"; ///< Matches the independent identifier test vector.
        std::string Text;                                                ///< User data, including embedded zeros.
        std::uint32_t Color = 0;                                         ///< RGBA value.

        /// @copydoc Packet::ReadPayload
        bool ReadPayload(Reader& reader) override
        {
            return reader.Read(Text, 8) && reader.Read(Color);
        }

        /// @copydoc Packet::WritePayload
        bool WritePayload(Writer& writer) const override
        {
            return writer.Write(Text, 8) && writer.Write(Color);
        }
    };

    /// @param bytes One invalid encoding.
    void Reject(std::initializer_list<std::uint8_t> bytes)
    {
        MemoryStream stream(std::span<const std::uint8_t>(bytes.begin(), bytes.size()));
        BinaryReader reader(stream);
        std::uint32_t value = 13;
        if (reader.ReadVarUInt(value) || value != 13 || reader.IsValid() || reader.Read(value))
            throw std::runtime_error("Accepted invalid varint or lost error status");
    }

    /// @tparam T Integer to check at its capacity limits.
    template <typename T>
    void CheckLimits()
    {
        std::array<std::uint8_t, 32> bytes;
        for (const T input : { std::numeric_limits<T>::min(), static_cast<T>(0), static_cast<T>(1), std::numeric_limits<T>::max() })
        {
            auto output = MemoryStream::Writable(bytes);
            BinaryWriter writer(output);
            if constexpr (std::is_signed_v<T>)
                writer.WriteVarInt(input);
            else
                writer.WriteVarUInt(input);
            MemoryStream stream(output.GetBytes());
            BinaryReader reader(stream);
            T value = 0;
            if constexpr (std::is_signed_v<T>)
                reader.ReadVarInt(value);
            else
                reader.ReadVarUInt(value);
            if (!output.IsValid() || !stream.IsValid() || stream.GetRemaining() || value != input)
                throw std::runtime_error("Integer limit changed on the wire");
        }
    }

    /// @return Zero after validating encoding, strict framing and malformed input.
    int Run()
    {
        CheckLimits<std::int8_t>();
        CheckLimits<std::int16_t>();
        CheckLimits<std::int32_t>();
        CheckLimits<std::int64_t>();
        CheckLimits<std::uint8_t>();
        CheckLimits<std::uint16_t>();
        CheckLimits<std::uint32_t>();
        CheckLimits<std::uint64_t>();
        Reject({ 128 });
        Reject({ 128, 0 });
        Reject({ 255, 255, 255, 255, 16 });
        Reject({ 128, 128, 128, 128, 128, 1 });

        constexpr std::array<std::uint8_t, 18> Wire = { 0x8a, 0x17, 0x65, 0x2e, 0x5e, 0x18, 0x7a, 0x91, 2, 0, 3, 'A', 0, 'B', 4, 3, 2, 1 };
        Chat message;
        message.Text.assign("A\0B", 3);
        message.Color = 0x01020304;
        std::array<std::uint8_t, 64> bytes = {};
        for (std::size_t length = 0; length < Wire.size(); ++length)
        {
            auto shortStream = MemoryStream::Writable(std::span(bytes).first(length));
            Packet::Writer writer(shortStream);
            const auto prefix = PacketView::Parse(std::span(Wire).first(length));
            if (message.Write(writer) || !shortStream.GetBytes().empty() || (prefix && Chat().Read(*prefix)))
                throw std::runtime_error("Partial packet treated as complete");
        }
        auto output = MemoryStream::Writable(bytes);
        Packet::Writer writer(output);
        Chat received;
        if (!message.Write(writer) || !std::ranges::equal(output.GetBytes(), Wire) ||
            !received.Read(PacketView::Parse(output.GetBytes()).value()) || received.Text != message.Text || received.Color != message.Color)
            throw std::runtime_error("Invalid header or payload encoding");
        if (received.Read(PacketView::Parse(bytes).value()))
            throw std::runtime_error("Accepted trailing bytes");
        for (const auto index : { 0, 8, 10 })
        {
            bytes[index] ^= 128;
            const auto changed = PacketView::Parse(output.GetBytes());
            if (changed && received.Read(*changed))
                throw std::runtime_error("Accepted a different type, revision or size");
            bytes[index] ^= 128;
        }
        output.Reset();
        message.Text = "excessive";
        if (message.Write(writer) || writer.IsValid())
            throw std::runtime_error("String exceeded field limit");
        output.Reset();
        const std::array<float, 3> values = { -3.5f, 2.f, .125f };
        std::array<float, 3> decoded = {};
        writer.Write(values);
        writer.Write(true);
        writer.Write(std::uint8_t(2));
        MemoryStream source(output.GetBytes());
        Packet::Reader reader(source);
        bool flag = false;
        if (!reader.Read(decoded) || values != decoded || !reader.Read(flag) || !flag || reader.Read(flag))
            throw std::runtime_error("Invalid array or boolean encoding");
        return 0;
    }

    const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run); ///< SDK packet format.
}
