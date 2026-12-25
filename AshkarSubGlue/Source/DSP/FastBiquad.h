#pragma once
#include <algorithm>
#include <cmath>

namespace ashkar::dsp {

struct FastBiquad {
    static constexpr double kPi = 3.14159265358979323846;

    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void reset() noexcept {
        z1 = 0.0;
        z2 = 0.0;
    }

    void setHighPass(double sr, double freqHz, double q = 0.70710678) noexcept {
        const double f = std::clamp(freqHz, 15.0, sr * 0.45);
        const double w0 = (2.0 * kPi * f) / std::max(8000.0, sr);
        const double cosW = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * std::max(0.2, q));
        const double a0 = 1.0 + alpha;
        b0 = ((1.0 + cosW) * 0.5) / a0;
        b1 = -(1.0 + cosW) / a0;
        b2 = ((1.0 + cosW) * 0.5) / a0;
        a1 = (-2.0 * cosW) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void setLowPass(double sr, double freqHz, double q = 0.70710678) noexcept {
        const double f = std::clamp(freqHz, 20.0, sr * 0.45);
        const double w0 = (2.0 * kPi * f) / std::max(8000.0, sr);
        const double cosW = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * std::max(0.2, q));
        const double a0 = 1.0 + alpha;
        b0 = ((1.0 - cosW) * 0.5) / a0;
        b1 = (1.0 - cosW) / a0;
        b2 = ((1.0 - cosW) * 0.5) / a0;
        a1 = (-2.0 * cosW) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void setPeaking(double sr, double freqHz, double q, double gainDb) noexcept {
        if (std::abs(gainDb) < 1e-4) {
            b0 = 1.0; b1 = 0.0; b2 = 0.0; a1 = 0.0; a2 = 0.0;
            return;
        }
        const double f = std::clamp(freqHz, 20.0, sr * 0.45);
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w0 = (2.0 * kPi * f) / std::max(8000.0, sr);
        const double cosW = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * std::max(0.3, q));
        const double a0 = 1.0 + alpha / A;
        b0 = (1.0 + alpha * A) / a0;
        b1 = (-2.0 * cosW) / a0;
        b2 = (1.0 - alpha * A) / a0;
        a1 = (-2.0 * cosW) / a0;
        a2 = (1.0 - alpha / A) / a0;
    }

    void setLowShelf(double sr, double freqHz, double gainDb) noexcept {
        if (std::abs(gainDb) < 1e-4) {
            b0 = 1.0; b1 = 0.0; b2 = 0.0; a1 = 0.0; a2 = 0.0;
            return;
        }
        const double f = std::clamp(freqHz, 20.0, sr * 0.45);
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w0 = (2.0 * kPi * f) / std::max(8000.0, sr);
        const double cosW = std::cos(w0);
        const double sinW = std::sin(w0);
        const double sqrtA = std::sqrt(A);
        const double alpha = (sinW * 0.5) * std::sqrt(2.0);
        const double a0 = (A + 1.0) + (A - 1.0) * cosW + 2.0 * sqrtA * alpha;
        b0 = (A * ((A + 1.0) - (A - 1.0) * cosW + 2.0 * sqrtA * alpha)) / a0;
        b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * cosW)) / a0;
        b2 = (A * ((A + 1.0) - (A - 1.0) * cosW - 2.0 * sqrtA * alpha)) / a0;
        a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * cosW)) / a0;
        a2 = ((A + 1.0) + (A - 1.0) * cosW - 2.0 * sqrtA * alpha) / a0;
    }

    float processSample(float in) noexcept {
        const double x = std::isfinite(in) ? static_cast<double>(in) : 0.0;
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return std::isfinite(y) ? static_cast<float>(y) : 0.0f;
    }
};

} // namespace ashkar::dsp
