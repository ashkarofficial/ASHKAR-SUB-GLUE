#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/AshkarLookAndFeel.h"
#include "UI/ActivationComponent.h"
#include "UI/LicenseStatusComponent.h"

class AshkarSubGlueEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit AshkarSubGlueEditor(AshkarSubGlueProcessor&);
    ~AshkarSubGlueEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncActivationOverlay();

    AshkarSubGlueProcessor& processor;
    ashkar::ui::AshkarLookAndFeel lnf;

    juce::TextButton autoAnalyzeBtn { "AUTO ANALYZE" };
    juce::TextButton manualModeBtn { "MANUAL" };
    juce::TextButton autoAlignBtn { "AUTO ALIGN PHASE" };
    juce::TextButton scSoloBtn { "LISTEN / SOLO SC" };
    juce::TextButton licenseInfoBtn { "LICENSE" };
    juce::Slider duckAmountKnob, attackKnob, releaseKnob, dynFocusKnob, dynDepthKnob, satKnob, mixKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> duckAtt, atkAtt, relAtt, focusAtt, depthAtt, satAtt, mixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> scSoloAtt;

    std::unique_ptr<ashkar::ui::ActivationComponent> activationOverlay;
    std::unique_ptr<ashkar::ui::LicenseStatusComponent> licenseStatusOverlay;

    float displayGrDb = 0.0f;
    float displayCorr = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AshkarSubGlueEditor)
};
