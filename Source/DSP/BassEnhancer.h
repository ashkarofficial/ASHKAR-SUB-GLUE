#pragma once
#include <JuceHeader.h>
#include <array>
#include <cmath>

namespace ashkar::dsp {

class BassEnhancer {
public:
    void prepare(double sampleRate, int maxBlockSize) {
        sr = sampleRate;
        juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(maxBlockSize), 1 };
        oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        oversampler->initProcessing(static_cast<size_t>(maxBlockSize));

        for (int ch = 0; ch < 2; ++ch) {
            lowWeightShelf[ch].prepare(spec);
            harmonicHpf[ch].prepare(spec);
            transientPeak[ch].prepare(spec);
            *harmonicHpf[ch].coefficients = *juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, 120.0f, 0.707f);
        }
        compEnv = 0.0f;
        fastTransEnv = 0.0f;
        slowTransEnv = 0.0f;
    }

    void updateParameters(float lowWeightDb, float crossoverHz) {
        auto shelf = juce::dsp::IIR::Coefficients<float>::makeLowShelf(
            sr, 50.0f, 0.707f, juce::Decibels::decibelsToGain(lowWeightDb));
        auto hpfC = juce::dsp::IIR::Coefficients<float>::makeHighPass(
            sr, juce::jmax(95.0f, crossoverHz * 0.72f), 0.707f);
        for (int ch = 0; ch < 2; ++ch) {
            *lowWeightShelf[ch].coefficients = *shelf;
            *harmonicHpf[ch].coefficients = *hpfC;
        }
    }

    void processBlock(juce::AudioBuffer<float>& buffer, bool enabled,
                      float satDrivePct, float harmonicsPct,
                      float transientPct, float glueCompPct, float mixPct) noexcept {
        if (!enabled) return;

        const int numCh = juce::jmin(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        const float mix = juce::jlimit(0.0f, 1.0f, mixPct * 0.01f);

        juce::AudioBuffer<float> dryCopy(numCh, numSamples);
        for (int ch = 0; ch < numCh; ++ch) dryCopy.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        // Pre-saturation low weight
        for (int ch = 0; ch < numCh; ++ch) {
            float* ptr = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
                ptr[i] = lowWeightShelf[ch].processSample(ptr[i]);
        }

        // 4x Oversampled nonlinear saturation & harmonic drive (alias-free!)
        auto block = juce::dsp::AudioBlock<float>(buffer).getSubsetChannelBlock(0, static_cast<size_t>(numCh));
        auto osBlock = oversampler->processSamplesUp(block);
        const float preGain = 1.0f + (satDrivePct * 0.01f) * 3.4f;
        const float postTrim = 1.0f / (1.0f + (satDrivePct * 0.01f) * 1.45f);
        const float k = 1.0f + (satDrivePct * 0.01f) * 14.0f;
        const float norm = std::tanh(k);

        for (size_t ch = 0; ch < osBlock.getNumChannels(); ++ch) {
            float* osPtr = osBlock.getChannelPointer(ch);
            for (size_t i = 0; i < osBlock.getNumSamples(); ++i) {
                const float x = osPtr[i] * preGain;
                osPtr[i] = (std::tanh(k * x + 0.14f * (satDrivePct * 0.01f) * x * x) / norm) * postTrim;
            }
        }
        oversampler->processSamplesDown(block);

        // Parallel harmonics, soft glue compression, transient punch & Dry/Wet crossfade
        for (int i = 0; i < numSamples; ++i) {
            for (int ch = 0; ch < numCh; ++ch) {
                const float dry = dryCopy.getSample(ch, i);
                float wet = buffer.getSample(ch, i);

                const float upper = harmonicHpf[ch].processSample(dry);
                wet += std::tanh(upper * 4.5f) * (harmonicsPct * 0.0085f);

                const float absW = std::abs(wet);
                compEnv = (absW > compEnv) ? (0.985f * compEnv + 0.015f * absW) : (0.9994f * compEnv + 0.0006f * absW);
                const float thresh = juce::Decibels::decibelsToGain(-6.0f - (glueCompPct * 0.26f));
                if (compEnv > thresh) {
                    const float ratio = 1.2f + (glueCompPct * 0.068f);
                    wet *= std::pow(thresh / (compEnv + 1e-6f), 1.0f - 1.0f / ratio);
                }

                // Dual-envelope transient preservation
                fastTransEnv = (absW > fastTransEnv) ? (0.85f * fastTransEnv + 0.15f * absW) : (0.995f * fastTransEnv + 0.005f * absW);
                slowTransEnv = 0.9992f * slowTransEnv + 0.0008f * absW;
                const float transDelta = std::max(0.0f, fastTransEnv - slowTransEnv);
                wet *= (1.0f + transDelta * (transientPct * 0.025f));

                buffer.setSample(ch, i, dry * (1.0f - mix) + wet * mix);
            }
        }
    }

private:
    double sr = 48000.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    std::array<juce::dsp::IIR::Filter<float>, 2> lowWeightShelf, harmonicHpf, transientPeak;
    float compEnv = 0.0f;
    float fastTransEnv = 0.0f;
    float slowTransEnv = 0.0f;
};

} // namespace ashkar::dsp
