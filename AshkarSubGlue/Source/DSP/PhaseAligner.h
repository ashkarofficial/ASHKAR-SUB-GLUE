#pragma once
#include <JuceHeader.h>
#include "FastBiquad.h"
#include <array>
#include <cmath>

namespace ashkar::dsp {

class PhaseAligner {
public:
    static constexpr int kCorrWindow = 1024;
    static constexpr int kMaxDelaySamples = 4096;

    void prepare(double sampleRate) {
        sr = juce::jmax(8000.0, sampleRate);
        delayLines[0].fill(0.0f);
        delayLines[1].fill(0.0f);
        kickHistory.fill(0.0f);
        bassHistory.fill(0.0f);
        monoSubSideHpf.setHighPass(sr, 90.0, 0.70710678);
        monoSubSideHpf.reset();
        writeIdx = 0;
        histIdx = 0;
        smoothedCorrelation = 0.0f;
    }

    float processBassSample(int ch, float sample, bool enabled, bool invertPolarity, float delayMs) noexcept {
        if (!enabled || ch < 0 || ch >= 2) return sample;
        const float inPol = invertPolarity ? -sample : sample;

        delayLines[ch][writeIdx] = inPol;
        const float delaySamples = juce::jlimit(0.0f, static_cast<float>(kMaxDelaySamples - 2),
                                                (delayMs * 0.001f) * static_cast<float>(sr));
        const int intDelay = static_cast<int>(delaySamples);
        const float frac = delaySamples - static_cast<float>(intDelay);

        const int idx0 = (writeIdx - intDelay + kMaxDelaySamples) % kMaxDelaySamples;
        const int idx1 = (idx0 - 1 + kMaxDelaySamples) % kMaxDelaySamples;
        return delayLines[ch][idx0] * (1.0f - frac) + delayLines[ch][idx1] * frac;
    }

    void processStereoMonoMaker(float& outL, float& outR, bool monoOutput, bool monoSub90Hz) noexcept {
        if (monoOutput) {
            const float mid = 0.5f * (outL + outR);
            outL = mid;
            outR = mid;
            return;
        }
        if (monoSub90Hz) {
            const float mid = 0.5f * (outL + outR);
            const float side = monoSubSideHpf.processSample(0.5f * (outL - outR));
            outL = mid + side;
            outR = mid - side;
        }
    }

    void advanceIndices(float kickMono, float bassPostMono) noexcept {
        writeIdx = (writeIdx + 1) % kMaxDelaySamples;
        kickHistory[histIdx] = std::isfinite(kickMono) ? kickMono : 0.0f;
        bassHistory[histIdx] = std::isfinite(bassPostMono) ? bassPostMono : 0.0f;
        histIdx = (histIdx + 1) % kCorrWindow;
        if ((histIdx & 63) == 0) updateCorrelation();
    }

    struct AlignResult { bool valid; float delayMs; bool invertPolarity; float bestCorrelation; };
    AlignResult computeAutoAlign() const noexcept {
        double totalE = 0.0;
        for (int i = 0; i < kCorrWindow; ++i) totalE += std::abs(kickHistory[i]) + std::abs(bassHistory[i]);
        if (totalE < 0.05) return { false, 0.0f, false, 0.0f };

        const int maxShift = juce::jmin(512, static_cast<int>(0.012 * sr));

        auto corrAt = [&](int shift) -> float {
            double meanK = 0.0, meanB = 0.0;
            const int count = kCorrWindow - shift;
            if (count < 64) return 0.0f;
            for (int i = shift; i < kCorrWindow; ++i) {
                meanK += kickHistory[(histIdx + i) % kCorrWindow];
                meanB += bassHistory[(histIdx + i - shift) % kCorrWindow];
            }
            meanK /= count;
            meanB /= count;

            double num = 0.0, denK = 0.0, denB = 0.0;
            for (int i = shift; i < kCorrWindow; ++i) {
                const double k = kickHistory[(histIdx + i) % kCorrWindow] - meanK;
                const double b = bassHistory[(histIdx + i - shift) % kCorrWindow] - meanB;
                num += k * b;
                denK += k * k;
                denB += b * b;
            }
            if (denK <= 1e-6 || denB <= 1e-6) return 0.0f;
            return juce::jlimit(-1.0f, 1.0f, static_cast<float>(num / std::sqrt(denK * denB)));
        };

        const float zeroCorr = corrAt(0);
        float bestScore = zeroCorr;
        float bestCorr = zeroCorr;
        int bestShift = 0;
        bool bestInv = false;
        if (-zeroCorr > bestScore) { bestScore = -zeroCorr; bestCorr = -zeroCorr; bestInv = true; }

        for (int shift = 2; shift <= maxShift; shift += 2) {
            const float c = corrAt(shift);
            const float delayPenalty = (static_cast<float>(shift) / static_cast<float>(juce::jmax(1, maxShift))) * 0.045f;
            if (c - delayPenalty > bestScore) { bestScore = c - delayPenalty; bestCorr = c; bestShift = shift; bestInv = false; }
            if (-c - delayPenalty > bestScore) { bestScore = -c - delayPenalty; bestCorr = -c; bestShift = shift; bestInv = true; }
        }

        if (bestCorr < 0.42f || (bestCorr - zeroCorr) < 0.06f) {
            return { true, 0.0f, false, zeroCorr };
        }
        return { true, static_cast<float>((bestShift / sr) * 1000.0), bestInv, juce::jlimit(-1.0f, 1.0f, bestCorr) };
    }

    float getCorrelation() const noexcept { return smoothedCorrelation; }

private:
    void updateCorrelation() noexcept {
        double num = 0.0, denK = 0.0, denB = 0.0;
        for (int i = 0; i < kCorrWindow; ++i) {
            num += kickHistory[i] * bassHistory[i];
            denK += kickHistory[i] * kickHistory[i];
            denB += bassHistory[i] * bassHistory[i];
        }
        if (denK > 1e-6 && denB > 1e-6) {
            const float c = juce::jlimit(-1.0f, 1.0f, static_cast<float>(num / std::sqrt(denK * denB)));
            smoothedCorrelation = 0.85f * smoothedCorrelation + 0.15f * c;
        }
    }

    double sr = 48000.0;
    FastBiquad monoSubSideHpf;
    std::array<std::array<float, kMaxDelaySamples>, 2> delayLines {};
    std::array<float, kCorrWindow> kickHistory {};
    std::array<float, kCorrWindow> bassHistory {};
    int writeIdx = 0;
    int histIdx = 0;
    float smoothedCorrelation = 0.0f;
};

} // namespace ashkar::dsp
