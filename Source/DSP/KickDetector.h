#pragma once
#include <JuceHeader.h>
#include <cmath>

namespace ashkar::dsp {

class KickDetector {
public:
    void prepare(double sampleRate, int maxBlockSize) {
        sr = sampleRate;
        juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(maxBlockSize), 1 };
        hpf.prepare(spec);
        lpf.prepare(spec);
        updateFilters(35.0f, 240.0f);
        reset();
    }

    void reset() {
        hpf.reset();
        lpf.reset();
        adaptiveFloorDb = -42.0f;
        envLinear = 0.0f;
        triggerActive = false;
        holdSamplesLeft = 0;
        retriggerGuardSamples = 0;
    }

    void updateFilters(float hpfHz, float lpfHz) {
        const float safeHpf = juce::jlimit(20.0f, 250.0f, hpfHz);
        const float safeLpf = juce::jlimit(safeHpf + 30.0f, 2000.0f, lpfHz);
        *hpf.coefficients = *juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, safeHpf, 0.707f);
        *lpf.coefficients = *juce::dsp::IIR::Coefficients<float>::makeLowPass(sr, safeLpf, 0.707f);
    }

    float processSample(float monoTriggerInput,
                        bool enabled,
                        bool autoMode,
                        float sensitivityPct,
                        float manualThresholdDb,
                        int holdSamples) noexcept {
        const float hpOut = hpf.processSample(monoTriggerInput);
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
            ? juce::jlimit(-44.0f, -4.0f, adaptiveFloorDb + (1.0f - sensNorm) * 20.0f + 6.0f)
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
        }

        return filtered;
    }

    bool isTriggerActive() const noexcept { return triggerActive; }
    float getDetectedLevel() const noexcept { return envLinear; }

private:
    double sr = 48000.0;
    juce::dsp::IIR::Filter<float> hpf, lpf;
    float adaptiveFloorDb = -42.0f;
    float envLinear = 0.0f;
    float lastFilteredSample = 0.0f;
    bool triggerActive = false;
    int holdSamplesLeft = 0;
    int retriggerGuardSamples = 0;
};

} // namespace ashkar::dsp
