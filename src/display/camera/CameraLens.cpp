#include "CameraLens.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <blackout/Preferences.hpp>
#include <blackout/ServiceRef.hpp>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <numbers>

namespace display
{
    namespace
    {
        constexpr int s_Minimum = 45, s_Maximum = 140, s_RetailFOV = 70;
        constexpr float s_HalfRadians = std::numbers::pi_v<float> / 360;
        constexpr blackout::Preference s_Defaults[]{
            { "fov", blackout::PreferenceType::Integer, s_RetailFOV },
            { "viewmodel_fov", blackout::PreferenceType::Integer, s_RetailFOV }
        };
        std::array<std::atomic<int>, 2> s_Angles{ s_RetailFOV, s_RetailFOV };
        std::mutex s_Mutex;
        const blackout::ModAPI* s_API;
    }

    void CameraLens::transform(float zoom, float aimedZoom, blackout::Projection& projection)
    {
        const int world = s_Angles[0], model = s_Angles[1];
        if (world == s_RetailFOV && model == s_RetailFOV)
            return;
        const float hip = aimedZoom > 1 ? std::clamp((aimedZoom - zoom) / (aimedZoom - 1), 0.f, 1.f) : 1.f;
        const auto scale = [hip](int angle)
        {
            return std::lerp(1.f, std::tan(angle * s_HalfRadians) / std::tan(s_RetailFOV * s_HalfRadians), hip);
        };
        const float view = scale(world);
        projection.ModelScale = view / scale(model);
        projection.ModelNearPlane = model > s_RetailFOV ? 0.08f : 0.f;
        if (view != 1.f)
        {
            projection.FieldOfView = std::atan(std::tan(projection.FieldOfView * s_HalfRadians) * view) / s_HalfRadians;
            projection.CullingScale = 1.f / view;
        }
    }

    void CameraLens::reset()
    {
        std::lock_guard lock(s_Mutex);
        blackout::ServiceRef<blackout::Preferences> prefs(*s_API, blackout::PreferencesService);
        if (prefs)
            prefs->write(s_Defaults);
        for (auto& angle : s_Angles)
            angle = s_RetailFOV;
    }

    void CameraLens::value(int control, int step, char* text, std::size_t size)
    {
        if (control < 0 || std::size_t(control) >= s_Angles.size())
            return;
        std::lock_guard lock(s_Mutex);
        int angle = s_Angles[control];
        if (step)
        {
            constexpr int count = s_Maximum - s_Minimum + 1;
            angle = s_Minimum + (angle - s_Minimum + count + step % count) % count;
            auto pref = s_Defaults[control];
            pref.Value = angle;
            blackout::ServiceRef<blackout::Preferences> prefs(*s_API, blackout::PreferencesService);
            if (prefs)
                prefs->write(pref);
            s_Angles[control] = angle;
        }
        std::snprintf(text, size, angle == s_RetailFOV ? "%d (DEFAULT)" : "%d", angle);
    }

    const blackout::SettingValues& CameraLens::controls()
    {
        static constexpr blackout::SettingValues s_Controls{ value, reset };
        return s_Controls;
    }

    bool CameraLens::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::Preferences> prefs(api, blackout::PreferencesService);
        if (!prefs)
            return false;
        s_API = &api;
        auto values = std::to_array(s_Defaults);
        prefs->read(values);
        for (std::size_t i = 0; i < values.size(); ++i)
            s_Angles[i] = static_cast<int>(std::clamp<std::int64_t>(values[i].Value, s_Minimum, s_Maximum));
        static constexpr blackout::CameraProjection s_Projection{ transform };
        return api.publishService(blackout::CameraProjectionService, &s_Projection);
    }
}
