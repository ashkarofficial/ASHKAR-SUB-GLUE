#pragma once
#include <JuceHeader.h>
#include <cmath>

namespace ashkar::dsp {

enum class DuckCurve { Linear = 0, Log, Exp, SCurve };

class SidechainDucker {
public:
    void prepare(double sampleRate) {
        sr = juce::jmax(8000.0, sampleRate);
        envelope = 0.0f;
        currentGainReductionDb = 0.0f;
    }

    float processGain(bool enabled,
                      bool triggerHigh,
                      float targetLevel,
                      float amountPct,
                      float attackMs,
                      float releaseMs,
                      bool aggressiveMode,
                      DuckCurve curve) noexcept {
        if (!enabled) {
            envelope *= 0.996f;
            currentGainReductionDb = 0.0f;
            return 1.0f;
        }

        const float atkCoeff = 1.0f - std::exp(-1.0f / (static_cast<float>(sr) * juce::jmax(0.5f, attackMs) * 0.001f));
        const float relCoeff = 1.0f - std::exp(-1.0f / (static_cast<float>(sr) * juce::jmax(20.0f, releaseMs) * 0.001f));

        if (triggerHigh)
            envelope += (targetLevel - envelope) * atkCoeff;
        else
            envelope += (0.0f - envelope) * relCoeff;

        float x = juce::jlimit(0.0f, 1.0f, envelope);
        switch (curve) {
            case DuckCurve::Linear: break;
            case DuckCurve::Log:    x = std::log1p(x * 9.0f) / std::log1p(9.0f); break;
            case DuckCurve::Exp:    x = (std::exp(x * 3.0f) - 1.0f) / (std::exp(3.0f) - 1.0f); break;
            case DuckCurve::SCurve: x = x * x * (3.0f - 2.0f * x); break;
        }
        if (aggressiveMode) x = std::pow(x, 0.70f);

        const float maxDb = (amountPct * 0.01f) * (aggressiveMode ? 28.0f : 19.0f);
        currentGainReductionDb = x * maxDb;
        return juce::Decibels::decibelsToGain(-currentGainReductionDb);
    }

    float getGainReductionDb() const noexcept { return currentGainReductionDb; }
    float getEnvelopeNorm() const noexcept { return envelope; }

private:
    double sr = 48000.0;
    float envelope = 0.0f;
    float currentGainReductionDb = 0.0f;
};

} // namespace ashkar::dsp
