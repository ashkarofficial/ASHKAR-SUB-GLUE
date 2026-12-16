#pragma once
#include <JuceHeader.h>
#include <array>

namespace ashkar::dsp {

class DynamicFrequencyDucker {
public:
    void prepare(double sampleRate, int maxBlockSize) {
        sr = sampleRate;
        juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(maxBlockSize), 1 };
        for (int ch = 0; ch < 2; ++ch) {
            lp1[ch].prepare(spec); lp2[ch].prepare(spec);
            hp1[ch].prepare(spec); hp2[ch].prepare(spec);
            notchFilter[ch].prepare(spec);
        }
        lastDynDb = 0.0f;
    }

    void updateCrossover(float crossoverHz) {
        const float safeX = juce::jlimit(100.0f, 400.0f, crossoverHz);
        auto lpC = juce::dsp::IIR::Coefficients<float>::makeLowPass(sr, safeX, 0.7071f);
        auto hpC = juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, safeX, 0.7071f);
        for (int ch = 0; ch < 2; ++ch) {
            *lp1[ch].coefficients = *lpC; *lp2[ch].coefficients = *lpC;
            *hp1[ch].coefficients = *hpC; *hp2[ch].coefficients = *hpC;
        }
    }

    void updateDynamicBand(float focusHz, float q, float cutDb) {
        lastDynDb = cutDb;
        const float gainFactor = juce::Decibels::decibelsToGain(-cutDb);
        auto coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sr, juce::jlimit(30.0f, 200.0f, focusHz), juce::jlimit(0.5f, 6.0f, q), gainFactor);
        for (int ch = 0; ch < 2; ++ch)
            *notchFilter[ch].coefficients = *coeffs;
    }

    float processSample(int ch, float sample, bool enabled) noexcept {
        if (!enabled) return sample;
        const float low = lp2[ch].processSample(lp1[ch].processSample(sample));
        const float carvedLow = notchFilter[ch].processSample(low);
        const float harmonics = hp2[ch].processSample(hp1[ch].processSample(sample));
        return carvedLow + harmonics;
    }

    float getLastCutDb() const noexcept { return lastDynDb; }

private:
    double sr = 48000.0;
    std::array<juce::dsp::IIR::Filter<float>, 2> lp1, lp2, hp1, hp2, notchFilter;
    float lastDynDb = 0.0f;
};

} // namespace ashkar::dsp
