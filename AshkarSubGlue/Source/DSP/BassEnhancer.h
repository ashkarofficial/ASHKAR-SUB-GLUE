#pragma once
#include <JuceHeader.h>
#include "FastBiquad.h"
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace ashkar::dsp {

class BassEnhancer {
public:
    static constexpr int kDryDelayCap = 256;

    void prepare(double sampleRate, int maxBlockSize) {
        sr = juce::jmax(8000.0, sampleRate);
        preparedBlockCap = juce::jmax(4096, maxBlockSize);
        oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        oversampler->initProcessing(static_cast<size_t>(preparedBlockCap));

        latencySamples = static_cast<int>(std::round(oversampler->getLatencyInSamples()));
        latencySamples = juce::jlimit(0, kDryDelayCap - 2, latencySamples);

        dryBuffer.setSize(2, preparedBlockCap, false, true, true);
        dryDelayRing[0].fill(0.0f);
        dryDelayRing[1].fill(0.0f);
        dryDelayWrite = 0;

        for (int ch = 0; ch < 2; ++ch) {
            lowWeightShelf[ch].reset();
            densityPeak[ch].reset();
            harmonicHpf[ch].reset();
            harmonicHpf[ch].setHighPass(sr, 120.0, 0.70710678);
        }
        lastLowWeightDb = -99.0f;
        lastDensityPct = -99.0f;
        lastCrossoverHz = -99.0f;
        compEnv = 0.0f;
        rmsTransEnv = 0.0f;
        fastTransEnv = 0.0f;
        slowTransEnv = 0.0f;
    }

    int getLatencySamples() const noexcept { return latencySamples; }

    void updateParameters(float lowWeightDb, float bassDensityPct, float crossoverHz) noexcept {
        if (std::abs(lowWeightDb - lastLowWeightDb) > 0.05f) {
            lastLowWeightDb = lowWeightDb;
            for (int ch = 0; ch < 2; ++ch)
                lowWeightShelf[ch].setLowShelf(sr, 50.0, lowWeightDb);
        }
        if (std::abs(bassDensityPct - lastDensityPct) > 0.1f) {
            lastDensityPct = bassDensityPct;
            const float gainDb = (juce::jlimit(0.0f, 100.0f, bassDensityPct) * 0.01f) * 4.5f;
            for (int ch = 0; ch < 2; ++ch)
                densityPeak[ch].setPeaking(sr, 95.0, 0.85, gainDb);
        }
        const float safeX = juce::jmax(95.0f, crossoverHz * 0.72f);
        if (std::abs(safeX - lastCrossoverHz) > 0.5f) {
            lastCrossoverHz = safeX;
            for (int ch = 0; ch < 2; ++ch)
                harmonicHpf[ch].setHighPass(sr, safeX, 0.70710678);
        }
    }

    void processBlock(juce::AudioBuffer<float>& buffer, bool enabled,
                      float satDrivePct, float harmonicsPct,
                      float transientPct, float glueCompPct, float mixPct) noexcept {
        const int numCh = juce::jmin(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (!oversampler || numCh <= 0 || numSamples <= 0 || preparedBlockCap <= 0 || dryBuffer.getNumSamples() <= 0)
            return;

        const float mix = juce::jlimit(0.0f, 1.0f, mixPct * 0.01f);
        float* chunkPtrs[2] { nullptr, nullptr };

        for (int offset = 0; offset < numSamples; ) {
            const int chunkLen = juce::jmin(preparedBlockCap, juce::jmin(dryBuffer.getNumSamples(), numSamples - offset));
            if (chunkLen <= 0) break;

            for (int ch = 0; ch < numCh; ++ch)
                chunkPtrs[ch] = buffer.getWritePointer(ch) + offset;
            juce::AudioBuffer<float> chunkBuf(chunkPtrs, numCh, chunkLen);

            // Always advance dry PDC delay line to preserve host latency synchronization cleanly
            for (int i = 0; i < chunkLen; ++i) {
                for (int ch = 0; ch < numCh; ++ch) {
                    const float dryIn = chunkBuf.getSample(ch, i);
                    dryDelayRing[ch][dryDelayWrite] = std::isfinite(dryIn) ? dryIn : 0.0f;
                    const int readIdx = (dryDelayWrite - latencySamples + kDryDelayCap) % kDryDelayCap;
                    dryBuffer.setSample(ch, i, dryDelayRing[ch][readIdx]);
                }
                dryDelayWrite = (dryDelayWrite + 1) % kDryDelayCap;
            }

            if (!enabled || mixPct <= 0.01f) {
                for (int ch = 0; ch < numCh; ++ch)
                    chunkBuf.copyFrom(ch, 0, dryBuffer, ch, 0, chunkLen);
                offset += chunkLen;
                continue;
            }

            // Pre-saturation low weight & bass density EQ
            for (int ch = 0; ch < numCh; ++ch) {
                float* ptr = chunkBuf.getWritePointer(ch);
                for (int i = 0; i < chunkLen; ++i)
                    ptr[i] = densityPeak[ch].processSample(lowWeightShelf[ch].processSample(ptr[i]));
            }

            // 4x Oversampled block runs always so halfband polyphase IIR latency matches dryBuffer
            auto block = juce::dsp::AudioBlock<float>(chunkBuf).getSubsetChannelBlock(0, static_cast<size_t>(numCh));
            auto osBlock = oversampler->processSamplesUp(block);

            if (satDrivePct > 0.01f) {
                const float satAmt = satDrivePct * 0.01f;
                const float preGain = 1.0f + satAmt * 1.4f;
                const float postTrim = 1.0f / (1.0f + satAmt * 0.65f);
                const float k = 1.0f + satAmt * 4.5f;
                const float norm = std::tanh(k);

                for (size_t ch = 0; ch < osBlock.getNumChannels(); ++ch) {
                    float* osPtr = osBlock.getChannelPointer(ch);
                    for (size_t i = 0; i < osBlock.getNumSamples(); ++i) {
                        const float x = osPtr[i] * preGain;
                        osPtr[i] = (std::tanh(k * x + 0.14f * satAmt * x * x) / norm) * postTrim;
                    }
                }
            }
            oversampler->processSamplesDown(block);

            // Parallel harmonics, soft glue compression, low-ripple RMS transient punch & phase-aligned Dry/Wet crossfade
            for (int i = 0; i < chunkLen; ++i) {
                for (int ch = 0; ch < numCh; ++ch) {
                    const float dry = dryBuffer.getSample(ch, i);
                    float wet = chunkBuf.getSample(ch, i);

                    if (harmonicsPct > 0.01f) {
                        const float upper = harmonicHpf[ch].processSample(dry);
                        wet += std::tanh(upper * 4.5f + 0.35f * upper * upper) * (harmonicsPct * 0.0085f);
                    }

                    const float absW = std::abs(wet);
                    if (glueCompPct > 0.01f) {
                        compEnv = (absW > compEnv) ? (0.985f * compEnv + 0.015f * absW) : (0.9994f * compEnv + 0.0006f * absW);
                        const float thresh = juce::Decibels::decibelsToGain(-6.0f - (glueCompPct * 0.26f));
                        if (compEnv > thresh) {
                            const float ratio = 1.2f + (glueCompPct * 0.068f);
                            wet *= std::pow(thresh / (compEnv + 1e-6f), 1.0f - 1.0f / ratio);
                        }
                    }

                    if (transientPct > 0.01f) {
                        rmsTransEnv = 0.992f * rmsTransEnv + 0.008f * absW;
                        fastTransEnv = (rmsTransEnv > fastTransEnv)
                            ? (0.95f * fastTransEnv + 0.05f * rmsTransEnv)
                            : (0.9985f * fastTransEnv + 0.0015f * rmsTransEnv);
                        slowTransEnv = 0.9998f * slowTransEnv + 0.0002f * rmsTransEnv;
                        const float transDelta = std::max(0.0f, fastTransEnv - slowTransEnv);
                        wet *= (1.0f + transDelta * (transientPct * 0.022f));
                    }

                    const float mixed = dry * (1.0f - mix) + wet * mix;
                    chunkBuf.setSample(ch, i, std::isfinite(mixed) ? mixed : 0.0f);
                }
            }

            offset += chunkLen;
        }
    }

private:
    double sr = 48000.0;
    int preparedBlockCap = 4096;
    int latencySamples = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> dryBuffer;
    std::array<std::array<float, kDryDelayCap>, 2> dryDelayRing {};
    int dryDelayWrite = 0;
    std::array<FastBiquad, 2> lowWeightShelf, densityPeak, harmonicHpf;
    float lastLowWeightDb = -99.0f;
    float lastDensityPct = -99.0f;
    float lastCrossoverHz = -99.0f;
    float compEnv = 0.0f;
    float rmsTransEnv = 0.0f;
    float fastTransEnv = 0.0f;
    float slowTransEnv = 0.0f;
};

} // namespace ashkar::dsp
