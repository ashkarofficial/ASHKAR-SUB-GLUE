#pragma once
#include <JuceHeader.h>
#include "FastBiquad.h"
#include <cmath>

namespace ashkar::dsp {

class KickDetector {
public:
    void prepare(double sampleRate, int /*maxBlockSize*/) {
        sr = juce::jmax(8000.0, sampleRate);
        lastHpfHz = -1.0f;
        lastLpfHz = -1.0f;
        updateFilters(35.0f, 240.0f);
        reset();
    }

    void reset() {
        hpf.reset();
        lpf.reset();
        adaptiveFloorDb = -44.0f;
        envLinear = 0.0f;
        triggerActive = false;
        holdSamplesLeft = 0;
        retriggerGuardSamples = 0;
    }

    void updateFilters(float hpfHz, float lpfHz) noexcept {
        const float safeHpf = juce::jlimit(20.0f, 250.0f, hpfHz);
        const float safeLpf = juce::jlimit(safeHpf + 30.0f, 2000.0f, lpfHz);
        if (std::abs(safeHpf - lastHpfHz) > 0.1f) {
            hpf.setHighPass(sr, safeHpf, 0.7071);
            lastHpfHz = safeHpf;
        }
        if (std::abs(safeLpf - lastLpfHz) > 0.1f) {
            lpf.setLowPass(sr, safeLpf, 0.7071);
            lastLpfHz = safeLpf;
        }
    }

    float processSample(float monoTriggerInput,
                        bool enabled,
                        bool autoMode,
                        float sensitivityPct,
                        float manualThresholdDb,
                        int holdSamples) noexcept {
        const float safeIn = std::isfinite(monoTriggerInput) ? monoTriggerInput : 0.0f;
        const float hpOut = hpf.processSample(safeIn);
        const float filtered = lpf.processSample(hpOut);
        lastFilteredSample = filtered;

        if (!enabled) {
            triggerActive = false;
            envLinear *= 0.995f;
            return filtered;
        }

        const float absVal = std::abs(filtered);
        const float levelDb = juce::Decibels::gainToDecibels(absVal + 1e-6f);

        if (levelDb < adaptiveFloorDb)
            adaptiveFloorDb = 0.995f * adaptiveFloorDb + 0.005f * levelDb;
        else
            adaptiveFloorDb = 0.9997f * adaptiveFloorDb + 0.0003f * levelDb;

        const float sensNorm = juce::jlimit(0.0f, 1.0f, sensitivityPct * 0.01f);
        const float effectiveThreshDb = autoMode
            ? juce::jlimit(-44.0f, -5.0f, adaptiveFloorDb + (1.0f - sensNorm) * 18.0f + 6.0f)
            : (manualThresholdDb - sensNorm * 8.0f);

        if (retriggerGuardSamples > 0) --retriggerGuardSamples;

        if (levelDb > effectiveThreshDb) {
            if (!triggerActive && retriggerGuardSamples == 0) {
                triggerActive = true;
                retriggerGuardSamples = static_cast<int>(sr * 0.042);
                holdSamplesLeft = holdSamples;
            }
            const float overshoot = juce::jlimit(0.58f, 1.0f, (levelDb - effectiveThreshDb) / 16.0f);
            envLinear = std::max(envLinear, overshoot);
            holdSamplesLeft = std::max(holdSamplesLeft, holdSamples);
        } else if (holdSamplesLeft > 0) {
            --holdSamplesLeft;
        } else {
            triggerActive = false;
            envLinear *= 0.9975f;
        }

        return filtered;
    }

    bool isTriggerActive() const noexcept { return triggerActive; }
    float getDetectedLevel() const noexcept { return envLinear; }

private:
    double sr = 48000.0;
    FastBiquad hpf, lpf;
    float lastHpfHz = -1.0f;
    float lastLpfHz = -1.0f;
    float adaptiveFloorDb = -44.0f;
    float envLinear = 0.0f;
    float lastFilteredSample = 0.0f;
    bool triggerActive = false;
    int holdSamplesLeft = 0;
    int retriggerGuardSamples = 0;
};

} // namespace ashkar::dsp
