#pragma once

#include <foundry/Export.hpp>
#include <foundry/Identifier.hpp>
#include <foundry/io/BinaryReader.hpp>
#include <foundry/io/BinaryWriter.hpp>
#include <foundry/io/MemoryStream.hpp>

#include <optional>

/// Transport, packets and named contexts shared by native mods.
namespace foundry::network
{
    /// A complete packet borrowed for the current dispatch, including unrecognized types.
    struct FOUNDRY_API PacketView
    {
        static constexpr std::size_t HeaderSize = 10; ///< Type followed by the format revision.
        Identifier Type;                              ///< Sender's qualified packet code.
        std::uint16_t Version;                        ///< Payload version, starting at one.
        std::span<const std::uint8_t> Bytes;          ///< Header and payload, excluding transport framing.

        /// @param bytes One application packet.
        /// @return A view if the header is valid, otherwise no value.
        static std::optional<PacketView> Parse(std::span<const std::uint8_t> bytes) noexcept;

        /// @return Borrowed bytes following the common header.
        std::span<const std::uint8_t> GetPayload() const noexcept
        {
            return Bytes.size() >= HeaderSize ? Bytes.subspan(HeaderSize) : std::span<const std::uint8_t>();
        }
    };

    /// Base for packet types. Only the payload belongs to the derived class.
    /// @note Codec methods run synchronously on the calling thread. The stream
    ///       and borrowed payloads are valid only during encoding or dispatch.
    class FOUNDRY_API Packet
    {
    public:
        using Reader = io::BinaryReader<io::MemoryStream>; ///< Reader bounded by this packet.
        using Writer = io::BinaryWriter<io::MemoryStream>; ///< Writer into reusable transport storage.

        /// Destroys a packet through its base.
        virtual ~Packet() = default;
        /// @return The stable code of the qualified packet name.
        virtual Identifier GetType() const noexcept = 0;
        /// @return Payload revision. Incompatible revisions have separate listeners.
        virtual std::uint16_t GetVersion() const noexcept = 0;

        /// Writes a header followed by the derived payload.
        /// @param writer Destination with sufficient space.
        /// @return False for an invalid header, rejected payload or exhausted buffer.
        bool Write(Writer& writer) const;

        /// Reads a complete previously framed packet.
        /// @param packet Header and data from PacketView::Parse.
        /// @return False on a type or version mismatch, failed field or trailing bytes.
        bool Read(const PacketView& packet);

    protected:
        /// @param writer Output after the common header.
        /// @return True after writing every payload field.
        virtual bool WritePayload(Writer& writer) const = 0;
        /// @param reader Only the payload of a compatible packet.
        /// @return True after consuming and validating every field.
        virtual bool ReadPayload(Reader& reader) = 0;
    };

    /// Supplies the stable type from the derived class's qualified Name.
    /// @tparam Derived Concrete packet with a static constexpr string named Name.
    /// @tparam Revision Payload layout version, starting at one.
    template <typename Derived, std::uint16_t Revision = 1>
    class PacketOf : public Packet
    {
    public:
        static_assert(Revision != 0);
        static constexpr std::uint16_t Version = Revision; ///< Version understood by this packet.

        /// @return Compile-time packet code.
        static constexpr Identifier GetID() noexcept
        {
            constexpr Identifier ID(Derived::Name);
            static_assert(ID, "packet Name must be namespace:local_name");
            return ID;
        }

        /// @copydoc Packet::GetType
        Identifier GetType() const noexcept final
        {
            return GetID();
        }

        /// @copydoc Packet::GetVersion
        std::uint16_t GetVersion() const noexcept final
        {
            return Version;
        }
    };
}
