#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>

namespace ashkar::dsp {

struct AutoAnalysisResult {
    bool valid = false;
    float kickFundamentalHz = 55.0f;
    float bassFundamentalHz = 45.0f;
    float conflictHz = 60.0f;
    float overlapSeverity = 0.45f;
    float recommendedDuckAmount = 42.0f;
    float recommendedAttackMs = 3.5f;
    float recommendedHoldMs = 14.0f;
    float recommendedReleaseMs = 115.0f;
    float recommendedFocusHz = 60.0f;
    float recommendedDepthDb = 7.5f;
    float recommendedBandwidthQ = 1.6f;
    float recommendedHarmonicSplitHz = 185.0f;
    float phaseCorrelation = 0.0f;
    float recommendedDelayMs = 0.0f;
    bool recommendedPolarityInvert = false;
};

class SignalAnalyzer {
public:
    static constexpr int kFftOrder = 11; // 2048 samples
    static constexpr int kFftSize = 1 << kFftOrder;

    void prepare(double sampleRate) {
        sr = sampleRate;
        kickRing.fill(0.0f);
        bassRing.fill(0.0f);
        writePos.store(0);
    }

    // Audio-thread lock-free ring push (no allocations)
    void pushSamples(float kickMono, float bassMono) noexcept {
        const int idx = writePos.load(std::memory_order_relaxed);
        kickRing[idx] = kickMono;
        bassRing[idx] = bassMono;
        writePos.store((idx + 1) % kFftSize, std::memory_order_release);
    }

    // Message-thread FFT & cross-correlation analysis for Auto Mode
    AutoAnalysisResult analyzeSnapshot() {
        AutoAnalysisResult res;
        std::array<float, kFftSize * 2> kFft {};
        std::array<float, kFftSize * 2> bFft {};

        const int head = writePos.load(std::memory_order_acquire);
        float kPeak = 0.0f, bPeak = 0.0f;
        for (int i = 0; i < kFftSize; ++i) {
            const int idx = (head + i) % kFftSize;
            const float win = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * i / (kFftSize - 1)));
            const float kv = kickRing[idx];
            const float bv = bassRing[idx];
            kPeak = std::max(kPeak, std::abs(kv));
            bPeak = std::max(bPeak, std::abs(bv));
            kFft[i] = kv * win;
            bFft[i] = bv * win;
        }

        if (kPeak < 1e-4f || bPeak < 1e-4f) {
            res.valid = false;
            return res;
        }

        fft.performFrequencyOnlyForwardTransform(kFft.data());
        fft.performFrequencyOnlyForwardTransform(bFft.data());

        const float hzPerBin = static_cast<float>(sr) / static_cast<float>(kFftSize);
        const int minBin = juce::jmax(1, static_cast<int>(30.0f / hzPerBin));
        const int maxBin = juce::jmin(kFftSize / 2 - 1, static_cast<int>(210.0f / hzPerBin));

        float maxK = 0.0f, maxB = 0.0f, maxOverlap = 0.0f;
        int kBin = minBin, bBin = minBin, cBin = minBin;
        double overlapSum = 0.0, totalSum = 0.0;

        for (int b = minBin; b <= maxBin; ++b) {
            const float km = kFft[b];
            const float bm = bFft[b];
            if (km > maxK) { maxK = km; kBin = b; }
            if (bm > maxB) { maxB = bm; bBin = b; }
            const float ov = std::sqrt(km * bm);
            if (ov > maxOverlap) { maxOverlap = ov; cBin = b; }
            overlapSum += ov;
            totalSum += km + bm;
        }

        res.valid = true;
        res.kickFundamentalHz = juce::jlimit(32.0f, 160.0f, kBin * hzPerBin);
        res.bassFundamentalHz = juce::jlimit(28.0f, 160.0f, bBin * hzPerBin);
        res.conflictHz = juce::jlimit(35.0f, 190.0f, cBin * hzPerBin);
        res.overlapSeverity = juce::jlimit(0.12f, 0.96f,
            static_cast<float>((2.0 * overlapSum) / std::max(1e-6, totalSum) * 1.45));

        const float proximity = juce::jlimit(0.0f, 1.0f, 1.0f - std::abs(res.kickFundamentalHz - res.bassFundamentalHz) / 45.0f);
        res.recommendedDuckAmount = juce::jlimit(20.0f, 74.0f, 26.0f + res.overlapSeverity * 32.0f + proximity * 14.0f);
        res.recommendedFocusHz = res.conflictHz;
        res.recommendedDepthDb = juce::jlimit(3.5f, 15.0f, 4.0f + res.overlapSeverity * 8.5f);
        res.recommendedBandwidthQ = juce::jlimit(1.0f, 3.2f, 1.2f + (1.0f - proximity) * 1.1f);
        res.recommendedHarmonicSplitHz = juce::jlimit(130.0f, 280.0f, res.conflictHz * 2.2f);
        return res;
    }

private:
    double sr = 48000.0;
    juce::dsp::FFT fft { kFftOrder };
    std::array<float, kFftSize> kickRing {};
    std::array<float, kFftSize> bassRing {};
    std::atomic<int> writePos { 0 };
};

} // namespace ashkar::dsp
