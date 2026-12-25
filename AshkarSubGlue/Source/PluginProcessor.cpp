#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

AshkarSubGlueProcessor::AshkarSubGlueProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, nullptr, "ASHKAR_SUB_GLUE_STATE", createParameterLayout()),
      presetManager(apvts) {
    const auto& specs = presetManager.getFactorySpecs();
    if (!specs.empty()) {
        activePresetId = specs[0].id;
        activePresetName = specs[0].name;
        activePresetCategory = specs[0].category;
    }
    savedAutoState = apvts.copyState();
    savedManualState = apvts.copyState();
}

juce::AudioProcessorValueTreeState::ParameterLayout AshkarSubGlueProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto pid = [](const char* id) { return juce::ParameterID { id, 1 }; };

    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("bypass"), "Bypass", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("input_gain"), "Input Gain", -12.0f, 12.0f, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("output_gain"), "Output Gain", -12.0f, 12.0f, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("kick_level"), "Kick Level", -12.0f, 6.0f, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("bass_level"), "Bass Level", -12.0f, 6.0f, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("mono_output"), "Mono Output", false));

    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("det_enabled"), "Detection On", true));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(pid("det_source"), "Source", juce::StringArray{"Internal", "Ext Sidechain"}, 0));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(pid("det_mode"), "Mode", juce::StringArray{"Auto", "Manual"}, 0));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("sensitivity"), "Sensitivity", 0.0f, 100.0f, 62.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("threshold_db"), "Threshold", -48.0f, 0.0f, -20.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("transient_det"), "Transient Detection", 0.0f, 100.0f, 68.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("sc_hpf"), "SC HPF", 20.0f, 250.0f, 35.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("sc_lpf"), "SC LPF", 80.0f, 2000.0f, 240.0f));
    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("sc_solo"), "SC Listen Solo", false));

    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("duck_enabled"), "Ducking On", true));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(pid("duck_mode"), "Duck Mode", juce::StringArray{"Natural", "Aggressive"}, 0));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(pid("duck_curve"), "Duck Curve", juce::StringArray{"Linear", "Log", "Exp", "S-Curve"}, 3));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("duck_amount"), "Duck Amount", 0.0f, 100.0f, 45.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("duck_attack"), "Attack", 0.5f, 50.0f, 4.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("duck_hold"), "Hold", 0.0f, 150.0f, 14.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("duck_release"), "Release", 20.0f, 500.0f, 115.0f));

    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("dyneq_enabled"), "Dyn EQ On", true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("dyn_focus"), "Focus Freq", 30.0f, 200.0f, 62.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("dyn_q"), "Bandwidth Q", 0.5f, 6.0f, 1.6f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("dyn_depth"), "Dyn Depth", 0.0f, 24.0f, 8.5f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("dyn_amount"), "Dyn Amount", 0.0f, 100.0f, 100.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("dyn_xover"), "Harmonic Split", 100.0f, 400.0f, 185.0f));

    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("phase_enabled"), "Phase On", true));
    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("phase_auto"), "Phase Auto Mode", true));
    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("phase_invert"), "Polarity Invert", false));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("phase_delay_ms"), "Phase Delay", 0.0f, 15.0f, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("phase_offset_deg"), "Fine Phase Offset", -180.0f, 180.0f, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("mono_sub"), "Sub <90Hz Mono", true));

    p.push_back(std::make_unique<juce::AudioParameterBool>(pid("glue_enabled"), "Glue On", true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("sat_drive"), "Saturation", 0.0f, 100.0f, 24.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("harmonics"), "Harmonics", 0.0f, 100.0f, 32.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("low_weight"), "Low Weight", -6.0f, 9.0f, 1.5f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("transient_pres"), "Transient", 0.0f, 100.0f, 48.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("bass_density"), "Bass Density", 0.0f, 100.0f, 44.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("glue_comp"), "Glue Comp", 0.0f, 100.0f, 36.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(pid("glue_mix"), "Dry/Wet Mix", 0.0f, 100.0f, 72.0f));
    return { p.begin(), p.end() };
}

bool AshkarSubGlueProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainIn != mainOut) return false;
    if (mainIn != juce::AudioChannelSet::mono() && mainIn != juce::AudioChannelSet::stereo()) {
        return false;
    }

    // Validate optional External Sidechain bus across VST3, AUv2 (Logic Pro), and AAX Native (Pro Tools)
    if (layouts.inputBuses.size() > 1) {
        const auto scIn = layouts.getChannelSet(true, 1);
        if (!scIn.isDisabled() &&
            scIn != juce::AudioChannelSet::mono() &&
            scIn != juce::AudioChannelSet::stereo()) {
            return false;
        }
    }
    return true;
}

void AshkarSubGlueProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    const double safeSr = juce::jmax(8000.0, sampleRate);
    const int safeBlock = juce::jmax(512, samplesPerBlock);
    inputGainSmooth.reset(safeSr, 0.015);
    outputGainSmooth.reset(safeSr, 0.015);
    kickDetector.prepare(safeSr, safeBlock);
    sidechainDucker.prepare(safeSr);
    dynamicEq.prepare(safeSr, safeBlock);
    phaseAligner.prepare(safeSr);
    bassEnhancer.prepare(safeSr, safeBlock);
    signalAnalyzer.prepare(safeSr);

    bypassDelayRing[0].fill(0.0f);
    bypassDelayRing[1].fill(0.0f);
    bypassDelayWrite = 0;
    setLatencySamples(bassEnhancer.getLatencySamples());
}

void AshkarSubGlueProcessor::releaseResources() {}

void AshkarSubGlueProcessor::switchMode(bool toAutoMode) {
    if (toAutoMode == currentAutoMode) return;
    if (currentAutoMode)
        savedAutoState = apvts.copyState();
    else
        savedManualState = apvts.copyState();

    currentAutoMode = toAutoMode;
    const auto& targetTree = toAutoMode ? savedAutoState : savedManualState;
    if (targetTree.isValid() && targetTree.hasType(apvts.state.getType()))
        apvts.replaceState(targetTree);
    if (auto* p = apvts.getParameter("det_mode"))
        p->setValueNotifyingHost(toAutoMode ? 0.0f : 1.0f);
}

bool AshkarSubGlueProcessor::loadFactoryPreset(const juce::String& presetId) {
    if (!presetManager.applyFactoryPreset(presetId)) return false;
    for (const auto& spec : presetManager.getFactorySpecs()) {
        if (presetId == spec.id) {
            activePresetId = spec.id;
            activePresetName = spec.name;
            activePresetCategory = spec.category;
            break;
        }
    }
    return true;
}

bool AshkarSubGlueProcessor::loadUserPreset(const juce::String& presetName) {
    juce::String cat;
    if (!presetManager.loadUserPreset(presetName, &cat)) return false;
    activePresetId = "user:" + presetName;
    activePresetName = presetName;
    activePresetCategory = cat.isNotEmpty() ? cat : "USER";
    if (auto* dm = apvts.getRawParameterValue("det_mode"))
        currentAutoMode = (*dm < 0.5f);
    return true;
}

void AshkarSubGlueProcessor::resetToFactoryDefault() {
    const auto& specs = presetManager.getFactorySpecs();
    if (!specs.empty()) loadFactoryPreset(specs[0].id);
    auto setP = [this](const char* id, float val) {
        if (auto* param = apvts.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(val));
    };
    setP("bypass", 0.0f);
    setP("input_gain", 0.0f);
    setP("output_gain", 0.0f);
    setP("kick_level", 0.0f);
    setP("bass_level", 0.0f);
    setP("mono_output", 0.0f);
    setP("det_enabled", 1.0f);
    setP("duck_enabled", 1.0f);
    setP("dyneq_enabled", 1.0f);
    setP("phase_enabled", 1.0f);
    setP("glue_enabled", 1.0f);
    setP("phase_delay_ms", 0.0f);
    setP("phase_invert", 0.0f);
    setP("phase_auto", 1.0f);
    setP("mono_sub", 1.0f);
    setP("sc_hpf", 35.0f);
    setP("sc_lpf", 240.0f);
    setP("sensitivity", 62.0f);
    setP("threshold_db", -20.0f);
    setP("sc_solo", 0.0f);
}

ashkar::dsp::AutoAnalysisResult AshkarSubGlueProcessor::runAutoAnalysisAndApply() {
    auto res = signalAnalyzer.analyzeSnapshot();
    if (!res.valid) return res;

    lastAnalysisResult = res;
    hasCompletedAnalysis = true;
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
    setParam("dyn_amount", 100.0f);
    setParam("dyn_q", res.recommendedBandwidthQ);
    setParam("dyn_xover", res.recommendedHarmonicSplitHz);
    savedAutoState = apvts.copyState();
    return res;
}

void AshkarSubGlueProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0) return;
    if (getBusCount(true) <= 0 || getBusCount(false) <= 0) return;
    const int mainInCh = getChannelCountOfBus(true, 0);
    const int mainOutCh = getChannelCountOfBus(false, 0);
    const int mainStartIn = getChannelIndexInProcessBlockBuffer(true, 0, 0);
    const int mainStartOut = getChannelIndexInProcessBlockBuffer(false, 0, 0);
    if (mainInCh <= 0 || mainOutCh <= 0 || mainStartIn < 0 || mainStartOut < 0 ||
        (mainStartIn + mainInCh) > buffer.getNumChannels() ||
        (mainStartOut + mainOutCh) > buffer.getNumChannels()) {
        return;
    }

    auto mainBus = getBusBuffer(buffer, true, 0);
    const int numCh = juce::jmin(2, mainBus.getNumChannels());
    const int numSamples = mainBus.getNumSamples();
    if (numCh <= 0 || numSamples <= 0) return;

    const auto* scBusPtr = (getBusCount(true) > 1) ? getBus(true, 1) : nullptr;
    const int scBusCh = (scBusPtr != nullptr) ? scBusPtr->getNumberOfChannels() : 0;
    const int scStartCh = (scBusPtr != nullptr) ? getChannelIndexInProcessBlockBuffer(true, 1, 0) : -1;
    const bool scBusActive = (scBusPtr != nullptr) && scBusPtr->isEnabled() &&
                             scBusCh > 0 && scStartCh >= 0 &&
                             (scStartCh + scBusCh) <= buffer.getNumChannels();
    auto scBus = scBusActive ? getBusBuffer(buffer, true, 1) : juce::AudioBuffer<float>();
    const int pdcDelay = juce::jlimit(0, 255, bassEnhancer.getLatencySamples());

    float inPeak = 0.0f;
    for (int c = 0; c < numCh; ++c) {
        for (int i = 0; i < numSamples; ++i) {
            const float v = std::abs(mainBus.getSample(c, i));
            if (std::isfinite(v) && v > inPeak) inPeak = v;
        }
    }
    const float inDb = juce::jlimit(-60.0f, 6.0f, juce::Decibels::gainToDecibels(inPeak + 1e-6f));
    const float prevIn = atomicInputDb.load(std::memory_order_relaxed);
    atomicInputDb.store(inDb > prevIn ? inDb : (0.85f * prevIn + 0.15f * inDb), std::memory_order_relaxed);
    atomicSignalPlaying.store(inPeak > 1e-4f, std::memory_order_relaxed);

    const bool scBusEnabled = scBusActive && (scBus.getNumChannels() > 0) && (scBus.getNumSamples() >= numSamples);
    const bool extScSelected = *apvts.getRawParameterValue("det_source") > 0.5f;
    const bool useExtSc = extScSelected && scBusEnabled;
    const float scGainScale = juce::Decibels::decibelsToGain(static_cast<float>(*apvts.getRawParameterValue("kick_level")));
    const float bassGainScale = juce::Decibels::decibelsToGain(static_cast<float>(*apvts.getRawParameterValue("bass_level")));

    // Maintain constant PDC latency during commercial activation lock or plugin bypass
    if (!licenseManager.isLicensed() || *apvts.getRawParameterValue("bypass") > 0.5f) {
        for (int i = 0; i < numSamples; ++i) {
            float bMono = 0.0f;
            float kMono = 0.0f;
            if (extScSelected && useExtSc) {
                for (int c = 0; c < scBus.getNumChannels(); ++c) {
                    const float scSample = scBus.getSample(c, i);
                    kMono += std::isfinite(scSample) ? scSample : 0.0f;
                }
                kMono = (kMono / static_cast<float>(scBus.getNumChannels())) * scGainScale;
            }
            for (int c = 0; c < numCh; ++c) {
                const float raw = mainBus.getSample(c, i);
                const float safeRaw = std::isfinite(raw) ? raw : 0.0f;
                bypassDelayRing[c][bypassDelayWrite] = safeRaw;
                const int rIdx = (bypassDelayWrite - pdcDelay + 256) % 256;
                mainBus.setSample(c, i, bypassDelayRing[c][rIdx]);
                bMono += safeRaw;
            }
            bMono /= static_cast<float>(juce::jmax(1, numCh));
            if (!extScSelected) kMono = bMono;
            signalAnalyzer.pushSamples(kMono, bMono);
            bypassDelayWrite = (bypassDelayWrite + 1) % 256;
        }
        atomicOutputDb.store(atomicInputDb.load(std::memory_order_relaxed), std::memory_order_relaxed);
        atomicGainReductionDb.store(0.0f, std::memory_order_relaxed);
        atomicDynEqReductionDb.store(0.0f, std::memory_order_relaxed);
        atomicDuckEnvelope.store(0.0f, std::memory_order_relaxed);
        atomicTriggerActive.store(false, std::memory_order_relaxed);
        return;
    }

    inputGainSmooth.setTargetValue(juce::Decibels::decibelsToGain(static_cast<float>(*apvts.getRawParameterValue("input_gain"))));
    outputGainSmooth.setTargetValue(juce::Decibels::decibelsToGain(static_cast<float>(*apvts.getRawParameterValue("output_gain"))));

    kickDetector.updateFilters(*apvts.getRawParameterValue("sc_hpf"), *apvts.getRawParameterValue("sc_lpf"));
    dynamicEq.updateCrossover(*apvts.getRawParameterValue("dyn_xover"));
    bassEnhancer.updateParameters(*apvts.getRawParameterValue("low_weight"),
                                  *apvts.getRawParameterValue("bass_density"),
                                  *apvts.getRawParameterValue("dyn_xover"));

    const double safeSr = juce::jmax(8000.0, getSampleRate());
    const int holdSamples = juce::jmax(0, static_cast<int>((*apvts.getRawParameterValue("duck_hold") * 0.001f) * static_cast<float>(safeSr)));

    const bool scSolo = *apvts.getRawParameterValue("sc_solo") > 0.5f;
    const bool detEn = *apvts.getRawParameterValue("det_enabled") > 0.5f;
    const bool autoDet = *apvts.getRawParameterValue("det_mode") < 0.5f;
    const float sens = *apvts.getRawParameterValue("sensitivity");
    const float thresh = *apvts.getRawParameterValue("threshold_db");

    const bool duckEn = *apvts.getRawParameterValue("duck_enabled") > 0.5f;
    const bool aggr = *apvts.getRawParameterValue("duck_mode") > 0.5f;
    const auto curve = static_cast<ashkar::dsp::DuckCurve>(juce::jlimit(0, 3, static_cast<int>(*apvts.getRawParameterValue("duck_curve"))));
    const float duckAmt = *apvts.getRawParameterValue("duck_amount");
    const float atkMs = *apvts.getRawParameterValue("duck_attack");
    const float relMs = *apvts.getRawParameterValue("duck_release");

    const bool dynEn = *apvts.getRawParameterValue("dyneq_enabled") > 0.5f;
    const float dynFocus = *apvts.getRawParameterValue("dyn_focus");
    const float dynQ = *apvts.getRawParameterValue("dyn_q");
    const float dynDepth = *apvts.getRawParameterValue("dyn_depth");
    const float dynScale = juce::jlimit(0.0f, 1.0f, *apvts.getRawParameterValue("dyn_amount") * 0.01f);

    const bool phaseEn = *apvts.getRawParameterValue("phase_enabled") > 0.5f;
    const bool polInv = *apvts.getRawParameterValue("phase_invert") > 0.5f;
    const float offsetDeg = *apvts.getRawParameterValue("phase_offset_deg");
    const float offsetMs = juce::jmax(0.0f, (offsetDeg / 360.0f) * (1000.0f / 60.0f));
    const float delayMs = *apvts.getRawParameterValue("phase_delay_ms") + offsetMs;

    const bool monoOut = *apvts.getRawParameterValue("mono_output") > 0.5f;
    const bool monoSub = *apvts.getRawParameterValue("mono_sub") > 0.5f;

    for (int i = 0; i < numSamples; ++i) {
        const float inG = inputGainSmooth.getNextValue();
        float trigIn = 0.0f;
        if (extScSelected) {
            if (useExtSc) {
                for (int c = 0; c < scBus.getNumChannels(); ++c) {
                    const float scSample = scBus.getSample(c, i);
                    trigIn += std::isfinite(scSample) ? scSample : 0.0f;
                }
                trigIn = (trigIn / static_cast<float>(scBus.getNumChannels())) * scGainScale;
            }
        } else {
            for (int c = 0; c < numCh; ++c) {
                const float mSample = mainBus.getSample(c, i);
                trigIn += std::isfinite(mSample) ? mSample : 0.0f;
            }
            trigIn = (trigIn / static_cast<float>(juce::jmax(1, numCh))) * inG * bassGainScale;
        }

        const float scFiltered = kickDetector.processSample(trigIn, detEn, autoDet, sens, thresh, holdSamples);
        const float duckGain = sidechainDucker.processGain(
            duckEn, kickDetector.isTriggerActive(), kickDetector.getDetectedLevel(),
            duckAmt, atkMs, relMs, aggr, curve);

        if ((i & 15) == 0) {
            dynamicEq.updateDynamicBand(dynFocus, dynQ, sidechainDucker.getEnvelopeNorm() * dynDepth * dynScale);
        }

        float bassPostMono = 0.0f;
        for (int c = 0; c < numCh; ++c) {
            float s = mainBus.getSample(c, i);
            bypassDelayRing[c][bypassDelayWrite] = std::isfinite(s) ? s : 0.0f;
            s = (std::isfinite(s) ? s : 0.0f) * inG * bassGainScale;
            s = phaseAligner.processBassSample(c, s, phaseEn, polInv, delayMs);
            s = dynamicEq.processSample(c, s, dynEn);
            s *= duckGain;
            mainBus.setSample(c, i, scSolo ? scFiltered : s);
            bassPostMono += s;
        }
        bypassDelayWrite = (bypassDelayWrite + 1) % 256;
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

        auto softCeiling = [](float x) noexcept -> float {
            if (!std::isfinite(x)) return 0.0f;
            const float ax = std::abs(x);
            if (ax <= 0.96f) return x;
            const float excess = (ax - 0.96f) / 0.039f;
            return (x >= 0.0f ? 1.0f : -1.0f) * (0.96f + 0.039f * std::tanh(excess));
        };

        for (int i = 0; i < numSamples; ++i) {
            const float outG = outputGainSmooth.getNextValue();
            if (numCh >= 2) {
                float outL = mainBus.getSample(0, i) * outG;
                float outR = mainBus.getSample(1, i) * outG;
                phaseAligner.processStereoMonoMaker(outL, outR, monoOut, monoSub);
                mainBus.setSample(0, i, softCeiling(outL));
                mainBus.setSample(1, i, softCeiling(outR));
            } else {
                for (int c = 0; c < numCh; ++c) {
                    mainBus.setSample(c, i, softCeiling(mainBus.getSample(c, i) * outG));
                }
            }
        }
    }

    float outPeak = 0.0f;
    for (int c = 0; c < numCh; ++c) {
        for (int i = 0; i < numSamples; ++i) {
            const float v = std::abs(mainBus.getSample(c, i));
            if (std::isfinite(v) && v > outPeak) outPeak = v;
        }
    }
    const float outDb = juce::jlimit(-60.0f, 6.0f, juce::Decibels::gainToDecibels(outPeak + 1e-6f));
    const float prevOut = atomicOutputDb.load(std::memory_order_relaxed);
    atomicOutputDb.store(outDb > prevOut ? outDb : (0.85f * prevOut + 0.15f * outDb), std::memory_order_relaxed);

    if (mainStartOut != mainStartIn) {
        auto outBus = getBusBuffer(buffer, false, 0);
        const int copyCh = juce::jmin(numCh, outBus.getNumChannels());
        for (int c = 0; c < copyCh; ++c)
            outBus.copyFrom(c, 0, mainBus, c, 0, numSamples);
    }

    atomicGainReductionDb.store(sidechainDucker.getGainReductionDb(), std::memory_order_relaxed);
    atomicDynEqReductionDb.store(dynEn ? dynamicEq.getLastCutDb() : 0.0f, std::memory_order_relaxed);
    atomicDuckEnvelope.store(sidechainDucker.getEnvelopeNorm(), std::memory_order_relaxed);
    atomicPhaseCorrelation.store(phaseAligner.getCorrelation(), std::memory_order_relaxed);
    atomicTriggerActive.store(kickDetector.isTriggerActive(), std::memory_order_relaxed);
}

AshkarSubGlueProcessor::AlignUiResult AshkarSubGlueProcessor::triggerAutoPhaseAlign() {
    const auto res = phaseAligner.computeAutoAlign();
    if (!res.valid) return {};
    if (auto* pDelay = apvts.getParameter("phase_delay_ms"))
        pDelay->setValueNotifyingHost(pDelay->convertTo0to1(res.delayMs));
    if (auto* pInv = apvts.getParameter("phase_invert"))
        pInv->setValueNotifyingHost(res.invertPolarity ? 1.0f : 0.0f);
    if (auto* pAuto = apvts.getParameter("phase_auto"))
        pAuto->setValueNotifyingHost(1.0f);
    return { true, res.delayMs, res.invertPolarity, res.bestCorrelation };
}

void AshkarSubGlueProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (currentAutoMode) savedAutoState = apvts.copyState();
    else savedManualState = apvts.copyState();

    juce::ValueTree wrapper("ASHKAR_SUB_GLUE_SESSION");
    wrapper.setProperty("activeMode", currentAutoMode ? "auto" : "manual", nullptr);
    wrapper.setProperty("activePresetId", activePresetId, nullptr);
    wrapper.setProperty("activePresetName", activePresetName, nullptr);
    wrapper.setProperty("activePresetCategory", activePresetCategory, nullptr);
    wrapper.addChild(savedAutoState.createCopy(), -1, nullptr);
    wrapper.addChild(savedManualState.createCopy(), -1, nullptr);
    std::unique_ptr<juce::XmlElement> xml(wrapper.createXml());
    if (xml != nullptr) copyXmlToBinary(*xml, destData);
}

void AshkarSubGlueProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (data == nullptr || sizeInBytes <= 0) return;
    if (auto xml = getXmlFromBinary(data, sizeInBytes)) {
        auto tree = juce::ValueTree::fromXml(*xml);
        if (!tree.isValid()) return;

        auto mergeIntoCurrentTree = [this](const juce::ValueTree& incoming) {
            if (!incoming.isValid() || !incoming.hasType(apvts.state.getType()))
                return juce::ValueTree{};
            auto merged = apvts.copyState();
            for (int i = 0; i < incoming.getNumChildren(); ++i) {
                const auto srcChild = incoming.getChild(i);
                const auto pid = srcChild.getProperty("id");
                if (pid.isVoid()) continue;
                auto dstChild = merged.getChildWithProperty("id", pid);
                if (dstChild.isValid() && srcChild.hasProperty("value"))
                    dstChild.setProperty("value", srcChild.getProperty("value"), nullptr);
            }
            return merged;
        };

        if (tree.hasType("ASHKAR_SUB_GLUE_SESSION") && tree.getNumChildren() >= 2) {
            auto mergedAuto = mergeIntoCurrentTree(tree.getChild(0));
            auto mergedMan = mergeIntoCurrentTree(tree.getChild(1));
            if (mergedAuto.isValid()) savedAutoState = mergedAuto;
            if (mergedMan.isValid()) savedManualState = mergedMan;
            currentAutoMode = tree.getProperty("activeMode", "auto").toString() == "auto";
            activePresetId = tree.getProperty("activePresetId", activePresetId).toString();
            activePresetName = tree.getProperty("activePresetName", activePresetName).toString();
            activePresetCategory = tree.getProperty("activePresetCategory", activePresetCategory).toString();
            const auto& targetTree = currentAutoMode ? savedAutoState : savedManualState;
            if (targetTree.isValid() && targetTree.hasType(apvts.state.getType()))
                apvts.replaceState(targetTree);
        } else if (tree.hasType(apvts.state.getType())) {
            auto merged = mergeIntoCurrentTree(tree);
            if (merged.isValid()) {
                apvts.replaceState(merged);
                if (auto* dm = apvts.getRawParameterValue("det_mode"))
                    currentAutoMode = (*dm < 0.5f);
                savedAutoState = apvts.copyState();
                savedManualState = apvts.copyState();
            }
        }
    }
}

juce::AudioProcessorEditor* AshkarSubGlueProcessor::createEditor() { return new AshkarSubGlueEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AshkarSubGlueProcessor(); }
