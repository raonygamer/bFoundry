#include <foundry/assets/Source.hpp>

#include <foundry/Runner.hpp>

#include <runner/Disc.hpp>

#include <format>

namespace foundry::assets
{
    std::vector<std::byte> Source::ReadStage() const
    {
        const auto* disc = GetRunner().Disc;
        if (!disc || !Stage)
            return {};
        if (Unit)
            return disc->ReadFile(std::format("levels/level_{:02}/stg_{:04}/StUnit{:02}.bin", Level, Stage, Unit));
        return disc->ReadFile(std::format("levels/level_{:02}/stg_{:04}/StLevel.bin", Level, Stage));
    }

    std::vector<std::byte> Source::ReadGeometry() const
    {
        const auto* disc = GetRunner().Disc;
        if (!disc || !Unit)
            return {};
        return disc->ReadFile(std::format("levels/level_{:02}/Unit_{:02}.bin", Level, Unit));
    }

    std::vector<std::byte> Source::ReadWeapons() const
    {
        const auto* disc = GetRunner().Disc;
        if (!disc || !Stage)
            return {};
        return disc->ReadFile(std::format("levels/level_{:02}/stg_{:04}/guns.bin", Level, Stage));
    }
}
