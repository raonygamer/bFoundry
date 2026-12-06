#pragma once
#include <array>
#include <limits>

namespace blackout::text
{
    struct EdgeFit
    {
        double NormalX = {}, NormalY = {}, Lower = {}, Upper = {};
        double Error = std::numeric_limits<double>::infinity();
        int Polarity = 1;
        bool Corner = {};

        double distance(double x, double y) const;
        static EdgeFit fit(const std::array<double, 9>& coverage);
    };
}
