#include <foundry/network/Transport.hpp>

namespace foundry::network
{
    std::string_view Describe(Error error) noexcept
    {
        switch (error)
        {
        case Error::InvalidOwner:
            return "inactive mod owner";
        case Error::InvalidName:
            return "invalid or foreign name";
        case Error::NameInUse:
            return "name already registered";
        case Error::InvalidOptions:
            return "invalid context options";
        case Error::Closed:
            return "connection unavailable";
        case Error::AlreadyOpen:
            return "transport already open";
        case Error::UnsupportedTransport:
            return "transport unavailable";
        case Error::InvalidEndpoint:
            return "invalid address or port";
        case Error::OpenFailed:
            return "socket open failed";
        case Error::EncodingFailed:
            return "invalid or oversized packet";
        case Error::QueueFull:
            return "send queue full";
        case Error::TimedOut:
            return "peer timed out";
        case Error::Protocol:
            return "invalid wire format";
        case Error::Disconnected:
            return "peer disconnected";
        case Error::Stopped:
            return "closed locally";
        case Error::Identity:
            return "local network identity unavailable";
        case Error::Authentication:
            return "peer identity verification failed";
        case Error::Restricted:
            return "outside the allowed network";
        }
        return "unknown network error";
    }
}
