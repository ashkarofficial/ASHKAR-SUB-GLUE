#include "PluginProcessor.h"
#include "PluginEditor.h"

AshkarSubGlueProcessor::AshkarSubGlueProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "ASHKAR_SUB_GLUE_STATE", createParameterLayout()),
      presetManager(apvts) {
    savedAutoState = apvts.copyState();
    savedManualState = apvts.copyState();
}

juce::AudioProcessorValueTreeState::ParameterLayout AshkarSubGlueProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back(std::make_unique<juce::AudioParameterBool>("bypass", "Bypass", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("input_gain", "Input Gain", -12.0f, 12.0f, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("output_gain", "Output Gain", -12.0f, 12.0f, 0.0f));

    p.push_back(std::make_unique<juce::AudioParameterBool>("det_enabled", "Detection On", true));
    p.push_back(std::make_unique<juce::AudioParameterChoice>("det_source", "Source", juce::StringArray{"Internal", "Ext Sidechain"}, 0));
    p.push_back(std::make_unique<juce::AudioParameterChoice>("det_mode", "Mode", juce::StringArray{"Auto", "Manual"}, 0));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("sensitivity", "Sensitivity", 0.0f, 100.0f, 62.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("threshold_db", "Threshold", -48.0f, 0.0f, -20.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("sc_hpf", "SC HPF", 20.0f, 250.0f, 35.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("sc_lpf", "SC LPF", 80.0f, 2000.0f, 240.0f));
    p.push_back(std::make_unique<juce::AudioParameterBool>("sc_solo", "SC Listen Solo", false));

    p.push_back(std::make_unique<juce::AudioParameterBool>("duck_enabled", "Ducking On", true));
    p.push_back(std::make_unique<juce::AudioParameterChoice>("duck_mode", "Duck Mode", juce::StringArray{"Natural", "Aggressive"}, 0));
    p.push_back(std::make_unique<juce::AudioParameterChoice>("duck_curve", "Duck Curve", juce::StringArray{"Linear", "Log", "Exp", "S-Curve"}, 3));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("duck_amount", "Duck Amount", 0.0f, 100.0f, 45.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("duck_attack", "Attack", 0.5f, 50.0f, 4.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("duck_hold", "Hold", 0.0f, 150.0f, 14.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("duck_release", "Release", 20.0f, 500.0f, 115.0f));

    p.push_back(std::make_unique<juce::AudioParameterBool>("dyneq_enabled", "Dyn EQ On", true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("dyn_focus", "Focus Freq", 30.0f, 200.0f, 62.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("dyn_q", "Bandwidth Q", 0.5f, 6.0f, 1.6f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("dyn_depth", "Dyn Depth", 0.0f, 24.0f, 8.5f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("dyn_xover", "Harmonic Split", 100.0f, 400.0f, 185.0f));

    p.push_back(std::make_unique<juce::AudioParameterBool>("phase_enabled", "Phase On", true));
    p.push_back(std::make_unique<juce::AudioParameterBool>("phase_invert", "Polarity Invert", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("phase_delay_ms", "Phase Delay", 0.0f, 15.0f, 0.0f));

    p.push_back(std::make_unique<juce::AudioParameterBool>("glue_enabled", "Glue On", true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("sat_drive", "Saturation", 0.0f, 100.0f, 24.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("harmonics", "Harmonics", 0.0f, 100.0f, 32.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("low_weight", "Low Weight", -6.0f, 9.0f, 1.5f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("transient_pres", "Transient", 0.0f, 100.0f, 48.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("glue_comp", "Glue Comp", 0.0f, 100.0f, 36.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>("glue_mix", "Dry/Wet Mix", 0.0f, 100.0f, 72.0f));
    return { p.begin(), p.end() };
}

bool AshkarSubGlueProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainIn != mainOut) return false;
    return mainIn == juce::AudioChannelSet::mono() || mainIn == juce::AudioChannelSet::stereo();
}

void AshkarSubGlueProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    inputGainSmooth.reset(sampleRate, 0.015);
    outputGainSmooth.reset(sampleRate, 0.015);
    kickDetector.prepare(sampleRate, samplesPerBlock);
    sidechainDucker.prepare(sampleRate);
    dynamicEq.prepare(sampleRate, samplesPerBlock);
    phaseAligner.prepare(sampleRate);
    bassEnhancer.prepare(sampleRate, samplesPerBlock);
    signalAnalyzer.prepare(sampleRate);
}

void AshkarSubGlueProcessor::releaseResources() {}

void AshkarSubGlueProcessor::switchMode(bool toAutoMode) {
    if (toAutoMode == currentAutoMode) return;
    if (currentAutoMode)
        savedAutoState = apvts.copyState();
    else
        savedManualState = apvts.copyState();

    currentAutoMode = toAutoMode;
    apvts.replaceState(toAutoMode ? savedAutoState : savedManualState);
    if (auto* p = apvts.getParameter("det_mode"))
        p->setValueNotifyingHost(toAutoMode ? 0.0f : 1.0f);
}

ashkar::dsp::AutoAnalysisResult AshkarSubGlueProcessor::runAutoAnalysisAndApply() {
    auto res = signalAnalyzer.analyzeSnapshot();
    if (!res.valid) return res;

    switchMode(true);
    auto setParam = [this](const juce::String& id, float raw) {
        if (auto* param = apvts.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(raw));
    };

    setParam("duck_amount", res.recommendedDuckAmount);
    setParam("duck_attack", res.recommendedAttackMs);
    setParam("duck_hold", res.recommendedHoldMs);
    setParam("duck_release", res.recommendedReleaseMs);
    setParam("dyn_focus", res.recommendedFocusHz);
    setParam("dyn_depth", res.recommendedDepthDb);
    setParam("dyn_q", res.recommendedBandwidthQ);
    setParam("dyn_xover", res.recommendedHarmonicSplitHz);
    savedAutoState = apvts.copyState();
    return res;
}

void AshkarSubGlueProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    if (*apvts.getRawParameterValue("bypass") > 0.5f) return;

    auto mainBus = getBusBuffer(buffer, true, 0);
    auto scBus = getBusBuffer(buffer, true, 1);

    // Check if DAW actually supplies non-silent external sidechain signal; fallback cleanly if silent
    bool extBusHasAudio = false;
    if (scBus.getNumChannels() > 0 && *apvts.getRawParameterValue("det_source") > 0.5f) {
        for (int c = 0; c < scBus.getNumChannels() && !extBusHasAudio; ++c)
            if (scBus.getMagnitude(c, 0, scBus.getNumSamples()) > 1e-6f) extBusHasAudio = true;
    }

    inputGainSmooth.setTargetValue(juce::Decibels::decibelsToGain(static_cast<float>(*apvts.getRawParameterValue("input_gain"))));
    outputGainSmooth.setTargetValue(juce::Decibels::decibelsToGain(static_cast<float>(*apvts.getRawParameterValue("output_gain"))));

    kickDetector.updateFilters(*apvts.getRawParameterValue("sc_hpf"), *apvts.getRawParameterValue("sc_lpf"));
    dynamicEq.updateCrossover(*apvts.getRawParameterValue("dyn_xover"));
    bassEnhancer.updateParameters(*apvts.getRawParameterValue("low_weight"), *apvts.getRawParameterValue("dyn_xover"));

    const int numCh = juce::jmin(2, mainBus.getNumChannels());
    const int numSamples = mainBus.getNumSamples();
    const int holdSamples = static_cast<int>((*apvts.getRawParameterValue("duck_hold") * 0.001f) * getSampleRate());

    const bool scSolo = *apvts.getRawParameterValue("sc_solo") > 0.5f;
    const bool detEn = *apvts.getRawParameterValue("det_enabled") > 0.5f;
    const bool autoDet = *apvts.getRawParameterValue("det_mode") < 0.5f;
    const float sens = *apvts.getRawParameterValue("sensitivity");
    const float thresh = *apvts.getRawParameterValue("threshold_db");

    const bool duckEn = *apvts.getRawParameterValue("duck_enabled") > 0.5f;
    const bool aggr = *apvts.getRawParameterValue("duck_mode") > 0.5f;
    const auto curve = static_cast<ashkar::dsp::DuckCurve>(static_cast<int>(*apvts.getRawParameterValue("duck_curve")));
    const float duckAmt = *apvts.getRawParameterValue("duck_amount");
    const float atkMs = *apvts.getRawParameterValue("duck_attack");
    const float relMs = *apvts.getRawParameterValue("duck_release");

    const bool dynEn = *apvts.getRawParameterValue("dyneq_enabled") > 0.5f;
    const float dynFocus = *apvts.getRawParameterValue("dyn_focus");
    const float dynQ = *apvts.getRawParameterValue("dyn_q");
    const float dynDepth = *apvts.getRawParameterValue("dyn_depth");

    const bool phaseEn = *apvts.getRawParameterValue("phase_enabled") > 0.5f;
    const bool polInv = *apvts.getRawParameterValue("phase_invert") > 0.5f;
    const float delayMs = *apvts.getRawParameterValue("phase_delay_ms");

    for (int i = 0; i < numSamples; ++i) {
        const float inG = inputGainSmooth.getNextValue();
        float trigIn = 0.0f;
        if (extBusHasAudio) {
            for (int c = 0; c < scBus.getNumChannels(); ++c) trigIn += scBus.getSample(c, i);
            trigIn = (trigIn / static_cast<float>(scBus.getNumChannels())) * inG;
        } else {
            for (int c = 0; c < numCh; ++c) trigIn += mainBus.getSample(c, i);
            trigIn = (trigIn / static_cast<float>(juce::jmax(1, numCh))) * inG;
        }

        const float scFiltered = kickDetector.processSample(trigIn, detEn, autoDet, sens, thresh, holdSamples);
        const float duckGain = sidechainDucker.processGain(
            duckEn, kickDetector.isTriggerActive(), kickDetector.getDetectedLevel(),
            duckAmt, atkMs, relMs, aggr, curve);

        dynamicEq.updateDynamicBand(dynFocus, dynQ, sidechainDucker.getEnvelopeNorm() * dynDepth);

        float bassPostMono = 0.0f;
        for (int c = 0; c < numCh; ++c) {
            float s = mainBus.getSample(c, i) * inG;
            s = phaseAligner.processBassSample(c, s, phaseEn, polInv, delayMs);
            s = dynamicEq.processSample(c, s, dynEn);
            s *= duckGain;
            mainBus.setSample(c, i, scSolo ? scFiltered : s);
            bassPostMono += s;
        }
        bassPostMono /= static_cast<float>(juce::jmax(1, numCh));
        signalAnalyzer.pushSamples(scFiltered, bassPostMono);
        phaseAligner.advanceIndices(scFiltered, bassPostMono);
    }

    if (!scSolo) {
        bassEnhancer.processBlock(mainBus, *apvts.getRawParameterValue("glue_enabled") > 0.5f,
                                  *apvts.getRawParameterValue("sat_drive"),
                                  *apvts.getRawParameterValue("harmonics"),
                                  *apvts.getRawParameterValue("transient_pres"),
                                  *apvts.getRawParameterValue("glue_comp"),
                                  *apvts.getRawParameterValue("glue_mix"));
        for (int i = 0; i < numSamples; ++i) {
            const float outG = outputGainSmooth.getNextValue();
            for (int c = 0; c < numCh; ++c) {
                const float limited = std::tanh(mainBus.getSample(c, i) * outG * 0.98f);
                mainBus.setSample(c, i, limited);
            }
        }
    }

    atomicGainReductionDb.store(sidechainDucker.getGainReductionDb());
    atomicPhaseCorrelation.store(phaseAligner.getCorrelation());
    atomicTriggerActive.store(kickDetector.isTriggerActive());
}

void AshkarSubGlueProcessor::triggerAutoPhaseAlign() {
    const auto res = phaseAligner.computeAutoAlign();
    if (!res.valid) return;
    if (auto* pDelay = apvts.getParameter("phase_delay_ms"))
        pDelay->setValueNotifyingHost(pDelay->convertTo0to1(res.delayMs));
    if (auto* pInv = apvts.getParameter("phase_invert"))
        pInv->setValueNotifyingHost(res.invertPolarity ? 1.0f : 0.0f);
}

void AshkarSubGlueProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (currentAutoMode) savedAutoState = apvts.copyState();
    else savedManualState = apvts.copyState();

    juce::ValueTree wrapper("ASHKAR_SUB_GLUE_SESSION");
    wrapper.setProperty("activeMode", currentAutoMode ? "auto" : "manual", nullptr);
    wrapper.addChild(savedAutoState.createCopy(), -1, nullptr);
    wrapper.addChild(savedManualState.createCopy(), -1, nullptr);
    std::unique_ptr<juce::XmlElement> xml(wrapper.createXml());
    copyXmlToBinary(*xml, destData);
}

void AshkarSubGlueProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes)) {
        auto tree = juce::ValueTree::fromXml(*xml);
        if (tree.hasType("ASHKAR_SUB_GLUE_SESSION") && tree.getNumChildren() >= 2) {
            savedAutoState = tree.getChild(0).createCopy();
            savedManualState = tree.getChild(1).createCopy();
            currentAutoMode = tree.getProperty("activeMode", "auto").toString() == "auto";
            apvts.replaceState(currentAutoMode ? savedAutoState : savedManualState);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AshkarSubGlueProcessor(); }
