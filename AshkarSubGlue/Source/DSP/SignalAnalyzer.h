#pragma once
#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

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

struct LiveSpectrumData {
    static constexpr int kPoints = 128;
    std::array<float, kPoints> kickDb {};
    std::array<float, kPoints> bassDb {};
    std::array<float, kPoints> combinedDb {};
    float conflictHz = 60.0f;
    float conflictSeverity = 0.0f;
    bool signalActive = false;
};

class SignalAnalyzer {
public:
    static constexpr int kFftOrder = 13; // 8192 samples (~5.86 Hz/bin @ 48 kHz)
    static constexpr int kFftSize = 1 << kFftOrder;

    SignalAnalyzer()
        : kickRing(kFftSize, 0.0f),
          bassRing(kFftSize, 0.0f),
          kFft(kFftSize * 2, 0.0f),
          bFft(kFftSize * 2, 0.0f),
          kTemp(kFftSize, 0.0f),
          bTemp(kFftSize, 0.0f),
          visSpecKick(kFftSize * 2, 0.0f),
          visSpecBass(kFftSize * 2, 0.0f) {}

    void prepare(double sampleRate) {
        sr = juce::jmax(8000.0, sampleRate);
        std::fill(kickRing.begin(), kickRing.end(), 0.0f);
        std::fill(bassRing.begin(), bassRing.end(), 0.0f);
        std::fill(kFft.begin(), kFft.end(), 0.0f);
        std::fill(bFft.begin(), bFft.end(), 0.0f);
        std::fill(kTemp.begin(), kTemp.end(), 0.0f);
        std::fill(bTemp.begin(), bTemp.end(), 0.0f);
        std::fill(visSpecKick.begin(), visSpecKick.end(), 0.0f);
        std::fill(visSpecBass.begin(), visSpecBass.end(), 0.0f);
        writePos.store(0, std::memory_order_release);
        lastVisHead = -1;
        lastSignalCounter = 0;
    }

    // Audio-thread lock-free ring push (zero allocations)
    void pushSamples(float kickMono, float bassMono) noexcept {
        if (kickRing.empty()) return;
        const int idx = writePos.load(std::memory_order_relaxed);
        kickRing[idx] = std::isfinite(kickMono) ? kickMono : 0.0f;
        bassRing[idx] = std::isfinite(bassMono) ? bassMono : 0.0f;
        writePos.store((idx + 1) % kFftSize, std::memory_order_release);
    }

    // Message-thread real-time CRT spectrum & conflict telemetry (zero audio-thread locks)
    void computeLiveSpectrum(LiveSpectrumData& out, bool zoomLowEnd) {
        if (kickRing.empty() || visSpecKick.empty()) {
            out.signalActive = false;
            out.kickDb.fill(-96.0f);
            out.bassDb.fill(-96.0f);
            out.combinedDb.fill(-96.0f);
            return;
        }

        const int head = writePos.load(std::memory_order_acquire);
        if (head == lastVisHead) {
            ++lastSignalCounter;
            if (lastSignalCounter > 4) {
                out.signalActive = false;
                out.conflictSeverity *= 0.8f;
                for (int i = 0; i < LiveSpectrumData::kPoints; ++i) {
                    out.kickDb[i] = juce::jmax(-96.0f, out.kickDb[i] - 4.0f);
                    out.bassDb[i] = juce::jmax(-96.0f, out.bassDb[i] - 4.0f);
                    out.combinedDb[i] = juce::jmax(-96.0f, out.combinedDb[i] - 4.0f);
                }
            }
            return;
        }
        lastVisHead = head;
        lastSignalCounter = 0;

        float peakSig = 0.0f;
        std::fill(visSpecKick.begin(), visSpecKick.end(), 0.0f);
        std::fill(visSpecBass.begin(), visSpecBass.end(), 0.0f);
        for (int i = 0; i < kFftSize; ++i) {
            const int idx = (head + i) % kFftSize;
            const float win = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * i / (kFftSize - 1)));
            const float kv = kickRing[idx];
            const float bv = bassRing[idx];
            peakSig = std::max(peakSig, std::max(std::abs(kv), std::abs(bv)));
            visSpecKick[i] = kv * win;
            visSpecBass[i] = bv * win;
        }

        if (peakSig < 1e-5f) {
            out.signalActive = false;
            out.conflictSeverity *= 0.8f;
            for (int i = 0; i < LiveSpectrumData::kPoints; ++i) {
                out.kickDb[i] = juce::jmax(-96.0f, out.kickDb[i] - 4.0f);
                out.bassDb[i] = juce::jmax(-96.0f, out.bassDb[i] - 4.0f);
                out.combinedDb[i] = juce::jmax(-96.0f, out.combinedDb[i] - 4.0f);
            }
            return;
        }

        out.signalActive = true;
        fft.performFrequencyOnlyForwardTransform(visSpecKick.data());
        fft.performFrequencyOnlyForwardTransform(visSpecBass.data());

        const float invNorm = 4.0f / static_cast<float>(kFftSize);
        const float hzPerBin = static_cast<float>(sr) / static_cast<float>(kFftSize);
        const float minHz = 20.0f;
        const float maxHz = zoomLowEnd ? 400.0f : 18000.0f;

        auto sampleSpec = [&](const std::vector<float>& spec, float hz) -> float {
            const float exactBin = hz / hzPerBin;
            const int b0 = juce::jlimit(1, kFftSize / 2 - 2, static_cast<int>(exactBin));
            const float frac = juce::jlimit(0.0f, 1.0f, exactBin - static_cast<float>(b0));
            return (spec[b0] * (1.0f - frac) + spec[b0 + 1] * frac) * invNorm;
        };

        for (int i = 0; i < LiveSpectrumData::kPoints; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(LiveSpectrumData::kPoints - 1);
            const float hz = minHz * std::pow(maxHz / minHz, t);
            const float km = sampleSpec(visSpecKick, hz);
            const float bm = sampleSpec(visSpecBass, hz);
            const float cm = std::sqrt(km * km + bm * bm);
            const float kdb = juce::jlimit(-96.0f, 0.0f, juce::Decibels::gainToDecibels(km + 1e-6f));
            const float bdb = juce::jlimit(-96.0f, 0.0f, juce::Decibels::gainToDecibels(bm + 1e-6f));
            const float cdb = juce::jlimit(-96.0f, 0.0f, juce::Decibels::gainToDecibels(cm + 1e-6f));
            out.kickDb[i] = 0.45f * out.kickDb[i] + 0.55f * kdb;
            out.bassDb[i] = 0.45f * out.bassDb[i] + 0.55f * bdb;
            out.combinedDb[i] = 0.45f * out.combinedDb[i] + 0.55f * cdb;
        }

        const int minBin = juce::jmax(1, static_cast<int>(30.0f / hzPerBin));
        const int maxBin = juce::jmin(kFftSize / 2 - 2, static_cast<int>(210.0f / hzPerBin));
        float maxOv = 0.0f;
        int cBin = minBin;
        double dotM = 0.0, kSq = 0.0, bSq = 0.0;
        for (int b = minBin; b <= maxBin; ++b) {
            const float km = visSpecKick[b];
            const float bm = visSpecBass[b];
            const float ov = std::sqrt(km * bm);
            if (ov > maxOv) { maxOv = ov; cBin = b; }
            dotM += static_cast<double>(km) * bm;
            kSq += static_cast<double>(km) * km;
            bSq += static_cast<double>(bm) * bm;
        }
        out.conflictHz = juce::jlimit(35.0f, 190.0f, static_cast<float>(cBin) * hzPerBin);
        const double cosSim = (kSq > 1e-12 && bSq > 1e-12) ? dotM / std::sqrt(kSq * bSq) : 0.0;
        out.conflictSeverity = 0.7f * out.conflictSeverity + 0.3f * juce::jlimit(0.0f, 1.0f, static_cast<float>(cosSim));
    }

    // Message-thread FFT & cross-correlation analysis for Auto Mode
    AutoAnalysisResult analyzeSnapshot() {
        AutoAnalysisResult res;
        if (kickRing.empty()) return res;

        const int head = writePos.load(std::memory_order_acquire);
        double kSum = 0.0, bSum = 0.0;
        for (int i = 0; i < kFftSize; ++i) {
            const int idx = (head + i) % kFftSize;
            kTemp[i] = kickRing[idx];
            bTemp[i] = bassRing[idx];
            kSum += kTemp[i];
            bSum += bTemp[i];
        }

        const float kMean = static_cast<float>(kSum / kFftSize);
        const float bMean = static_cast<float>(bSum / kFftSize);

        float kAcPeak = 0.0f, bAcPeak = 0.0f;
        std::fill(kFft.begin(), kFft.end(), 0.0f);
        std::fill(bFft.begin(), bFft.end(), 0.0f);

        for (int i = 0; i < kFftSize; ++i) {
            const float win = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * i / (kFftSize - 1)));
            const float kv = kTemp[i] - kMean;
            const float bv = bTemp[i] - bMean;
            kAcPeak = std::max(kAcPeak, std::abs(kv));
            bAcPeak = std::max(bAcPeak, std::abs(bv));
            kFft[i] = kv * win;
            bFft[i] = bv * win;
        }

        // Reject silent or DC-only inputs
        if (kAcPeak < 1e-4f || bAcPeak < 1e-4f) {
            res.valid = false;
            return res;
        }

        fft.performFrequencyOnlyForwardTransform(kFft.data());
        fft.performFrequencyOnlyForwardTransform(bFft.data());

        const float hzPerBin = static_cast<float>(sr) / static_cast<float>(kFftSize);
        const int minBin = juce::jmax(1, static_cast<int>(30.0f / hzPerBin));
        const int maxBin = juce::jmin(kFftSize / 2 - 2, static_cast<int>(210.0f / hzPerBin));

        float maxK = 0.0f, maxB = 0.0f, maxOverlap = 0.0f;
        int kBin = minBin, bBin = minBin, cBin = minBin;
        double dotMag = 0.0, kMagSq = 0.0, bMagSq = 0.0;
        double dotPow = 0.0, kPowSq = 0.0, bPowSq = 0.0;

        for (int b = minBin; b <= maxBin; ++b) {
            const float km = kFft[b];
            const float bm = bFft[b];
            if (km > maxK) { maxK = km; kBin = b; }
            if (bm > maxB) { maxB = bm; bBin = b; }
            const float ov = std::sqrt(km * bm);
            if (ov > maxOverlap) { maxOverlap = ov; cBin = b; }
            dotMag += static_cast<double>(km) * bm;
            kMagSq += static_cast<double>(km) * km;
            bMagSq += static_cast<double>(bm) * bm;
            const double kp = static_cast<double>(km) * km;
            const double bp = static_cast<double>(bm) * bm;
            dotPow += kp * bp;
            kPowSq += kp * kp;
            bPowSq += bp * bp;
        }

        auto interpBin = [&](const std::vector<float>& spec, int bin) -> float {
            const float a = spec[juce::jmax(1, bin - 1)];
            const float b = spec[bin];
            const float c = spec[juce::jmin(kFftSize / 2 - 1, bin + 1)];
            const float den = a - 2.0f * b + c;
            const float delta = std::abs(den) > 1e-12f ? juce::jlimit(-0.5f, 0.5f, 0.5f * (a - c) / den) : 0.0f;
            return (static_cast<float>(bin) + delta) * hzPerBin;
        };

        res.valid = true;
        res.kickFundamentalHz = juce::jlimit(32.0f, 160.0f, interpBin(kFft, kBin));
        res.bassFundamentalHz = juce::jlimit(28.0f, 160.0f, interpBin(bFft, bBin));
        res.conflictHz = juce::jlimit(35.0f, 190.0f, static_cast<float>(cBin) * hzPerBin);
        const double cosMag = (kMagSq > 1e-12 && bMagSq > 1e-12) ? dotMag / std::sqrt(kMagSq * bMagSq) : 0.0;
        const double cosPow = (kPowSq > 1e-18 && bPowSq > 1e-18) ? dotPow / std::sqrt(kPowSq * bPowSq) : 0.0;
        res.overlapSeverity = juce::jlimit(0.12f, 0.96f, static_cast<float>(0.6 * cosMag + 0.4 * cosPow));

        // Time-domain cross-correlation around loudest kick onset (delay Bass to align with Kick)
        const int searchLen = juce::jmin(kFftSize, static_cast<int>(sr * 0.5));
        int peakIdx = 0;
        float peakAbs = 0.0f;
        for (int i = 0; i < searchLen; ++i) {
            const float v = std::abs(kTemp[i] - kMean);
            if (v > peakAbs) { peakAbs = v; peakIdx = i; }
        }
        const int winStart = juce::jmax(0, peakIdx - static_cast<int>(sr * 0.005));
        const int winLen = juce::jmin(static_cast<int>(sr * 0.08), searchLen - winStart);
        auto corrAt = [&](int shift) -> float {
            double sK = 0.0, sB = 0.0;
            int cnt = 0;
            for (int i = 0; i < winLen; ++i) {
                const int bIdx = winStart + i - shift;
                if (bIdx < 0 || bIdx >= searchLen) continue;
                sK += kTemp[winStart + i];
                sB += bTemp[bIdx];
                ++cnt;
            }
            if (cnt < 64) return 0.0f;
            const double mK = sK / cnt, mB = sB / cnt;
            double num = 0.0, dK = 0.0, dB = 0.0;
            for (int i = 0; i < winLen; ++i) {
                const int bIdx = winStart + i - shift;
                if (bIdx < 0 || bIdx >= searchLen) continue;
                const double kv = kTemp[winStart + i] - mK;
                const double bv = bTemp[bIdx] - mB;
                num += kv * bv;
                dK += kv * kv;
                dB += bv * bv;
            }
            const double den = std::sqrt(dK * dB);
            return den > 1e-8 ? static_cast<float>(num / den) : 0.0f;
        };
        if (winLen >= 128) {
            const float c0 = corrAt(0);
            res.phaseCorrelation = c0;
            float bestAbs = std::abs(c0);
            float bestSigned = c0;
            int bestShift = 0;
            const int maxShift = static_cast<int>(sr * 0.02);
            for (int s = 0; s <= maxShift; ++s) {
                const float c = corrAt(s);
                if (std::abs(c) > bestAbs) { bestAbs = std::abs(c); bestSigned = c; bestShift = s; }
            }
            if (bestAbs >= 0.42f && (bestAbs - std::abs(c0)) >= 0.06f) {
                res.recommendedDelayMs = static_cast<float>(bestShift) * 1000.0f / static_cast<float>(sr);
                res.recommendedPolarityInvert = (bestSigned < -0.08f);
            } else {
                res.recommendedDelayMs = 0.0f;
                res.recommendedPolarityInvert = (c0 < -0.18f);
            }
        }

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
    std::vector<float> kickRing, bassRing, kFft, bFft, kTemp, bTemp, visSpecKick, visSpecBass;
    std::atomic<int> writePos { 0 };
    int lastVisHead = -1;
    int lastSignalCounter = 0;
};

} // namespace ashkar::dsp
