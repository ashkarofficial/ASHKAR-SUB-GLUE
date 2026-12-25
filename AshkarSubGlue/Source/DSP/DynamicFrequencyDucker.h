#pragma once
#include <JuceHeader.h>
#include "FastBiquad.h"
#include <array>
#include <cmath>

namespace ashkar::dsp {

class DynamicFrequencyDucker {
public:
    void prepare(double sampleRate, int /*maxBlockSize*/) {
        sr = juce::jmax(8000.0, sampleRate);
        for (int ch = 0; ch < 2; ++ch) {
            lp1[ch].reset(); lp2[ch].reset();
            hp1[ch].reset(); hp2[ch].reset();
            notchFilter[ch].reset();
        }
        lastCrossoverHz = -1.0f;
        lastFocusHz = -1.0f;
        lastQ = -1.0f;
        lastDynDb = 0.0f;
        updateCrossover(185.0f);
        updateDynamicBand(62.0f, 1.6f, 0.0f);
    }

    void updateCrossover(float crossoverHz) noexcept {
        const float safeX = juce::jlimit(100.0f, 400.0f, crossoverHz);
        if (std::abs(safeX - lastCrossoverHz) < 0.25f) return;
        lastCrossoverHz = safeX;
        for (int ch = 0; ch < 2; ++ch) {
            lp1[ch].setLowPass(sr, safeX, 0.70710678);
            lp2[ch].setLowPass(sr, safeX, 0.70710678);
            hp1[ch].setHighPass(sr, safeX, 0.70710678);
            hp2[ch].setHighPass(sr, safeX, 0.70710678);
        }
    }

    void updateDynamicBand(float focusHz, float q, float cutDb) noexcept {
        const float safeFocus = juce::jlimit(30.0f, juce::jmin(200.0f, lastCrossoverHz * 0.96f), focusHz);
        const float safeQ = juce::jlimit(0.5f, 6.0f, q);
        const float safeCut = juce::jlimit(0.0f, 24.0f, cutDb);

        if (std::abs(safeCut - lastDynDb) < 0.02f &&
            std::abs(safeFocus - lastFocusHz) < 0.1f &&
            std::abs(safeQ - lastQ) < 0.01f) {
            return;
        }
        lastDynDb = safeCut;
        lastFocusHz = safeFocus;
        lastQ = safeQ;
        for (int ch = 0; ch < 2; ++ch) {
            notchFilter[ch].setPeaking(sr, safeFocus, safeQ, -safeCut);
        }
    }

    float processSample(int ch, float sample, bool enabled) noexcept {
        if (!enabled || (lastDynDb <= 0.001f) || ch < 0 || ch >= 2) return sample;
        const float low = lp2[ch].processSample(lp1[ch].processSample(sample));
        const float carvedLow = notchFilter[ch].processSample(low);
        const float harmonics = hp2[ch].processSample(hp1[ch].processSample(sample));
        return carvedLow + harmonics;
    }

    float getLastCutDb() const noexcept { return lastDynDb; }

private:
    double sr = 48000.0;
    std::array<FastBiquad, 2> lp1, lp2, hp1, hp2, notchFilter;
    float lastCrossoverHz = 185.0f;
    float lastFocusHz = 62.0f;
    float lastQ = 1.6f;
    float lastDynDb = 0.0f;
};

} // namespace ashkar::dsp
