#pragma once

#include <foundry/ModIdentity.hpp>
#include <foundry/network/Connection.hpp>
#include <foundry/network/Subscription.hpp>

#include <concepts>
#include <functional>
#include <typeinfo>
#include <utility>

namespace foundry::network
{
    /// Listens to one context's received packets, independent of the event bus.
    /// @note Handlers run on the title thread. Packet views and decoded data
    ///       are borrowed only for the call. Copy the connection for later replies.
    class FOUNDRY_API PacketListener
    {
    public:
        /// An empty view refuses all subscriptions.
        PacketListener() = default;
        using Handler = std::function<void(const PacketView&, const Connection&, Transport)>; ///< Raw receive handler.
        using Binding = std::expected<Subscription, Error>;                                   ///< Live subscription or the reason it was refused.

        /// Observes every framed application packet, including unknown revisions.
        /// @param self Loader identity of the observing mod.
        /// @param handler Receives packet, sender and actual protocol before typed handlers.
        /// @return A subscription if the context and caller are active.
        [[nodiscard]] Binding Subscribe(const ModIdentity& self, Handler handler) const;

        /// Registers a packet in the caller's namespace and receives it.
        /// @tparam T Concrete packet with a qualified Name and default constructor.
        /// @tparam Callback Function accepting a packet and optionally the sender and transport.
        /// @param self Loader identity owning the packet namespace.
        /// @param callback Receiver for this type and revision.
        /// @return A subscription, or a name, owner or type conflict.
        template <std::derived_from<Packet> T, typename Callback>
        [[nodiscard]] Binding Register(const ModIdentity& self, Callback&& callback) const
        {
            constexpr std::string_view Name = T::Name;
            if (Name.substr(0, Name.find(':')) != self.Namespace)
                return std::unexpected(Error::InvalidName);
            return Subscribe<T>(self, std::forward<Callback>(callback));
        }

        /// Listens to a packet from any namespace using its wire name and revision.
        /// Handlers using the same concrete C++ type share a decode. Independent
        /// types in other modules read their own payload from the same bytes.
        /// @tparam T Concrete packet with a qualified Name and default constructor.
        /// @tparam Callback Function accepting a packet and optionally the sender and transport.
        /// @param self Loader identity of the observing mod.
        /// @param callback Receiver for this type and revision.
        /// @return A subscription or a name, owner or type conflict.
        template <std::derived_from<Packet> T, typename Callback>
        [[nodiscard]] Binding Subscribe(const ModIdentity& self, Callback&& callback) const
        {
            return Bind(self, T::Name, T::GetID(), T::Version, typeid(T), [](const PacketView& view, const Delivery& deliver)
            {
                T packet;
                if (packet.Read(view))
                    deliver(packet);
            }, [receive = std::forward<Callback>(callback)](const Packet& packet, const Connection& source, Transport via) mutable
            {
                const auto& decoded = static_cast<const T&>(packet);
                if constexpr (std::invocable<Callback&, const T&, const Connection&, Transport>)
                    receive(decoded, source, via);
                else if constexpr (std::invocable<Callback&, const T&, const Connection&>)
                    receive(decoded, source);
                else
                    receive(decoded);
            });
        }

    private:
        friend class PacketReceiver;
        friend class detail::ListenerTable;
        friend struct detail::ListenerBinding;

        using Delivery = std::function<void(const Packet&)>;                                   ///< Synchronous sink borrowing the decoder's stack object.
        using Decoder = void (*)(const PacketView&, const Delivery&);                          ///< Validates and delivers at most once.
        using TypedHandler = std::function<void(const Packet&, const Connection&, Transport)>; ///< Checked by type at subscription.

        /// @param table Directory owned by the context.
        explicit PacketListener(std::weak_ptr<detail::ListenerTable> table) noexcept;

        /// @param self Observer identity.
        /// @param name Full packet name retained for collision checks.
        /// @param id Compiled packet identifier.
        /// @param version Exact revision.
        /// @param type Concrete shared C++ type.
        /// @param decode Stack decoder owned by this observer's module.
        /// @param handler Typed dispatch adapter.
        /// @return Subscription or registration error.
        Binding Bind(const ModIdentity& self, std::string_view name, Identifier id, std::uint16_t version, const std::type_info& type, Decoder decode, TypedHandler handler) const;

        std::weak_ptr<detail::ListenerTable> listeners; ///< Shared by all views of one context.
    };
}
