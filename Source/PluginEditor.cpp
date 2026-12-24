#include "PluginEditor.h"

AshkarSubGlueEditor::AshkarSubGlueEditor(AshkarSubGlueProcessor& p)
    : AudioProcessorEditor(&p), processor(p) {
    setLookAndFeel(&lnf);
    setResizable(true, true);
    setResizeLimits(765, 495, 1632, 1056);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio(1020.0 / 660.0);
    setSize(1020, 660);

    auto initKnob = [this](juce::Slider& s) {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
        addAndMakeVisible(s);
    };

    initKnob(duckAmountKnob); initKnob(attackKnob); initKnob(releaseKnob);
    initKnob(dynFocusKnob); initKnob(dynDepthKnob); initKnob(satKnob); initKnob(mixKnob);

    duckAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "duck_amount", duckAmountKnob);
    atkAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "duck_attack", attackKnob);
    relAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "duck_release", releaseKnob);
    focusAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "dyn_focus", dynFocusKnob);
    depthAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "dyn_depth", dynDepthKnob);
    satAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "sat_drive", satKnob);
    mixAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "glue_mix", mixKnob);

    scSoloBtn.setClickingTogglesState(true);
    addAndMakeVisible(scSoloBtn);
    scSoloAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "sc_solo", scSoloBtn);

    autoAnalyzeBtn.onClick = [this] { processor.runAutoAnalysisAndApply(); };
    manualModeBtn.onClick = [this] { processor.switchMode(false); };
    autoAlignBtn.onClick = [this] { processor.triggerAutoPhaseAlign(); };
    licenseInfoBtn.onClick = [this] {
        licenseStatusOverlay = std::make_unique<ashkar::ui::LicenseStatusComponent>(
            processor.getLicenseManager(), [this] { licenseStatusOverlay.reset(); });
        addAndMakeVisible(*licenseStatusOverlay);
        licenseStatusOverlay->setBounds(getLocalBounds());
    };

    addAndMakeVisible(autoAnalyzeBtn);
    addAndMakeVisible(manualModeBtn);
    addAndMakeVisible(autoAlignBtn);
    addAndMakeVisible(licenseInfoBtn);

    syncActivationOverlay();
    startTimerHz(30);
}

AshkarSubGlueEditor::~AshkarSubGlueEditor() { setLookAndFeel(nullptr); }

void AshkarSubGlueEditor::syncActivationOverlay() {
    if (!processor.getLicenseManager().isLicensed()) {
        if (!activationOverlay) {
            activationOverlay = std::make_unique<ashkar::ui::ActivationComponent>(
                processor.getLicenseManager(), [this] {
                    activationOverlay.reset();
                    repaint();
                });
            addAndMakeVisible(*activationOverlay);
            activationOverlay->setBounds(getLocalBounds());
        }
    } else {
        activationOverlay.reset();
    }
}

void AshkarSubGlueEditor::timerCallback() {
    displayGrDb = processor.atomicGainReductionDb.load();
    displayCorr = processor.atomicPhaseCorrelation.load();
    repaint();
}

void AshkarSubGlueEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xFFF6EEDB));
    g.setColour(juce::Colour(0xFFCF6352));
    g.fillRect(0, 0, getWidth(), 48);

    g.setColour(juce::Colour(0xFFFAF3E3));
    g.setFont(19.0f);
    g.drawText("ASHKAR SUB-GLUE", 18, 8, 320, 32, juce::Justification::centredLeft);

    // Vintage Wood CRT Housing & Amber Phosphor Screen
    g.setColour(juce::Colour(0xFF7D5639));
    g.fillRoundedRectangle(20.0f, 64.0f, static_cast<float>(getWidth() - 40), 210.0f, 16.0f);
    g.setColour(juce::Colour(0xFF160B05));
    g.fillRoundedRectangle(32.0f, 76.0f, static_cast<float>(getWidth() - 64), 186.0f, 14.0f);

    g.setColour(juce::Colour(0xFFF5C531));
    g.setFont(14.0f);
    g.drawText("LOW-END CRT ANALYZER   |   GR: -" + juce::String(displayGrDb, 1) +
               " dB   |   PHASE CORR: " + juce::String(displayCorr, 2),
               48, 88, 620, 24, juce::Justification::centredLeft);
}

void AshkarSubGlueEditor::resized() {
    licenseInfoBtn.setBounds(getWidth() - 108, 10, 90, 28);

    auto area = getLocalBounds().reduced(24);
    area.removeFromTop(276);
    auto topBtns = area.removeFromTop(34);
    autoAnalyzeBtn.setBounds(topBtns.removeFromLeft(140));
    topBtns.removeFromLeft(10);
    manualModeBtn.setBounds(topBtns.removeFromLeft(110));
    topBtns.removeFromLeft(10);
    autoAlignBtn.setBounds(topBtns.removeFromLeft(160));
    topBtns.removeFromLeft(10);
    scSoloBtn.setBounds(topBtns.removeFromLeft(140));

    area.removeFromTop(14);
    const int kw = area.getWidth() / 7;
    duckAmountKnob.setBounds(area.removeFromLeft(kw));
    attackKnob.setBounds(area.removeFromLeft(kw));
    releaseKnob.setBounds(area.removeFromLeft(kw));
    dynFocusKnob.setBounds(area.removeFromLeft(kw));
    dynDepthKnob.setBounds(area.removeFromLeft(kw));
    satKnob.setBounds(area.removeFromLeft(kw));
    mixKnob.setBounds(area.removeFromLeft(kw));

    if (activationOverlay) activationOverlay->setBounds(getLocalBounds());
    if (licenseStatusOverlay) licenseStatusOverlay->setBounds(getLocalBounds());
}
