#include <foundry/black/FirstPersonFile.hpp>

#include <cmath>
#include <cstring>

namespace black
{
    std::optional<float> AnimationTrack::FindTrigger(std::span<const std::byte> bank, std::string_view channel, std::string_view action) const noexcept
    {
        if (channel.empty() || action.empty() || !Triggers || Triggers > bank.size() || TriggerCount > (bank.size() - Triggers) / sizeof(AnimationTrigger))
            return {};
        const auto matches = [bank](std::size_t offset, std::string_view name)
        {
            return offset && offset < bank.size() && name.size() < bank.size() - offset &&
                   bank[offset + name.size()] == std::byte{} && !std::memcmp(bank.data() + offset, name.data(), name.size());
        };
        std::optional<float> frame;
        for (std::size_t i = 0; i < TriggerCount; ++i)
        {
            AnimationTrigger trigger;
            std::memcpy(&trigger, bank.data() + Triggers + i * sizeof(trigger), sizeof(trigger));
            if (!matches(trigger.Name, channel))
                continue;
            if (!trigger.Arguments || trigger.Arguments > bank.size() || sizeof(AnimationArgument) > bank.size() - trigger.Arguments)
                return {};
            AnimationArgument argument;
            std::memcpy(&argument, bank.data() + trigger.Arguments, sizeof(argument));
            if (argument.Format != 2 || !matches(argument.Text, action))
                continue;
            if (!(trigger.Frame >= 0.f && std::isfinite(trigger.Frame)))
                return {};
            if (!frame || trigger.Frame < *frame)
                frame = trigger.Frame;
        }
        return frame;
    }
}
