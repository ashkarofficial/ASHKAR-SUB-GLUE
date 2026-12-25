#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include "DSP/KickDetector.h"
#include "DSP/SidechainDucker.h"
#include "DSP/DynamicFrequencyDucker.h"
#include "DSP/PhaseAligner.h"
#include "DSP/BassEnhancer.h"
#include "DSP/SignalAnalyzer.h"
#include "Presets/PresetManager.h"
#include "License/LicenseManager.h"

class AshkarSubGlueProcessor : public juce::AudioProcessor {
public:
    AshkarSubGlueProcessor();
    ~AshkarSubGlueProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ASHKAR SUB-GLUE"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.15; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void switchMode(bool toAutoMode);
    bool isCurrentAutoMode() const noexcept { return currentAutoMode; }
    ashkar::dsp::AutoAnalysisResult runAutoAnalysisAndApply();
    const ashkar::dsp::AutoAnalysisResult& getLastAnalysisResult() const noexcept { return lastAnalysisResult; }
    bool hasAnalysisResult() const noexcept { return hasCompletedAnalysis; }

    struct AlignUiResult { bool valid = false; float delayMs = 0.0f; bool invert = false; float correlation = 0.0f; };
    AlignUiResult triggerAutoPhaseAlign();

    bool loadFactoryPreset(const juce::String& presetId);
    bool loadUserPreset(const juce::String& presetName);
    void resetToFactoryDefault();

    juce::String getActivePresetId() const { return activePresetId; }
    juce::String getActivePresetName() const { return activePresetName; }
    juce::String getActivePresetCategory() const { return activePresetCategory; }

    ashkar::license::LicenseManager& getLicenseManager() noexcept { return licenseManager; }
    ashkar::presets::PresetManager& getPresetManager() noexcept { return presetManager; }
    ashkar::dsp::SignalAnalyzer& getSignalAnalyzer() noexcept { return signalAnalyzer; }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> atomicGainReductionDb { 0.0f };
    std::atomic<float> atomicDynEqReductionDb { 0.0f };
    std::atomic<float> atomicDuckEnvelope { 0.0f };
    std::atomic<float> atomicPhaseCorrelation { 0.0f };
    std::atomic<float> atomicInputDb { -60.0f };
    std::atomic<float> atomicOutputDb { -60.0f };
    std::atomic<bool> atomicTriggerActive { false };
    std::atomic<bool> atomicSignalPlaying { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::ValueTree savedAutoState;
    juce::ValueTree savedManualState;
    bool currentAutoMode = true;
    juce::String activePresetId { "sub-glue-punch-dynamic" };
    juce::String activePresetName { "SUB-GLUE PUNCH - DYNAMIC" };
    juce::String activePresetCategory { "GENERAL PURPOSE" };
    ashkar::dsp::AutoAnalysisResult lastAnalysisResult;
    bool hasCompletedAnalysis = false;

    std::array<std::array<float, 256>, 2> bypassDelayRing {};
    int bypassDelayWrite = 0;

    ashkar::license::LicenseManager licenseManager;
    juce::SmoothedValue<float> inputGainSmooth, outputGainSmooth;
    ashkar::dsp::KickDetector kickDetector;
    ashkar::dsp::SidechainDucker sidechainDucker;
    ashkar::dsp::DynamicFrequencyDucker dynamicEq;
    ashkar::dsp::PhaseAligner phaseAligner;
    ashkar::dsp::BassEnhancer bassEnhancer;
    ashkar::dsp::SignalAnalyzer signalAnalyzer;
    ashkar::presets::PresetManager presetManager;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AshkarSubGlueProcessor)
};
