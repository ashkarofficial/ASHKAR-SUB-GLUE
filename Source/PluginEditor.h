#pragma once
#include <JuceHeader.h>
#include <array>
#include <functional>
#include <memory>
#include <vector>
#include "PluginProcessor.h"
#include "UI/AshkarLookAndFeel.h"
#include "UI/ActivationComponent.h"
#include "UI/LicenseStatusComponent.h"

namespace ashkar::ui {

class LabeledKnob : public juce::Component {
public:
    LabeledKnob(juce::AudioProcessorValueTreeState& apvts,
                const juce::String& paramId,
                const juce::String& labelText,
                const juce::String& accent,
                const juce::String& unitText,
                int decimalPlaces,
                float defaultVal,
                bool isSmall = false);

    void resized() override;
    void setEnabledState(bool shouldEnable);

    juce::Slider slider;
    std::function<void(float)> onValueModified;

private:
    juce::Label nameLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    bool smallStyle = false;
    bool syncingGuard = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LabeledKnob)
};

class DuckingCurveBox : public juce::Component {
public:
    void updateState(float amtPct, float atkMs, float holdMs, float relMs,
                     int curveIdx, bool aggressive, float liveEnvNorm, bool active);
    void paint(juce::Graphics& g) override;

private:
    float amount = 45.0f, attackMs = 4.0f, holdMs = 14.0f, releaseMs = 115.0f, liveEnv = 0.0f;
    int curve = 3;
    bool aggrMode = false, isActive = false;
};

class CrtAnalyzerPanel : public juce::Component {
public:
    explicit CrtAnalyzerPanel(AshkarSubGlueProcessor& p);
    void tickTelemetry();
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void drawMeterColumn(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& lbl,
                         float dbVal, float pct, juce::Colour fillCol, bool invert) const;

    AshkarSubGlueProcessor& processor;
    juce::TextButton zoomLowBtn { "20-400 Hz" };
    juce::TextButton zoomFullBtn { "FULL 20K" };
    bool zoomLowEnd = true;

    ashkar::dsp::LiveSpectrumData specData;
    float inDb = -60.0f, outDb = -60.0f, grDb = 0.0f, dynDb = 0.0f, corr = 0.0f;
    bool trigActive = false, bypassed = false, scSolo = false, dynEqOn = true, playing = false;
    float scHpf = 35.0f, scLpf = 240.0f, dynFocus = 62.0f, dynDepth = 8.5f, dynQ = 1.6f;

    juce::Rectangle<float> meterPanelBounds;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrtAnalyzerPanel)
};

class ModuleCard : public juce::Component {
public:
    enum class HeaderTheme { Teal, Amber, Coral, Split };
    ModuleCard(const juce::String& titleText,
               const juce::String& subtitleText,
               HeaderTheme themeType,
               juce::AudioProcessorValueTreeState& apvts,
               const juce::String& toggleParamId);

    void setModuleActive(bool on);
    juce::Rectangle<int> getBodyBounds() const { return bodyArea; }
    int getHeaderHeight() const { return headerH; }
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    juce::String title, subtitle;
    HeaderTheme theme;
    juce::TextButton powerBtn { "ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAtt;
    juce::Rectangle<int> bodyArea;
    int headerH = 38;
    bool isOn = true;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModuleCard)
};

class PresetBrowserOverlay : public juce::Component {
public:
    PresetBrowserOverlay(AshkarSubGlueProcessor& p,
                         std::function<void()> onPresetApplied,
                         std::function<void()> onCloseRequested);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void refreshList();

private:
    struct Entry {
        bool isUser = false;
        juce::String id, name, category, description;
        float duckAmount = 45.0f, releaseMs = 115.0f, dynFocusHz = 62.0f, dynDepthDb = 8.5f, satDrive = 24.0f;
    };

    void triggerApplied() { if (onApplied) onApplied(); }
    void triggerClose() { if (onClose) onClose(); }

    AshkarSubGlueProcessor& processor;
    std::function<void()> onApplied;
    std::function<void()> onClose;

    juce::TextButton saveToggleBtn { "+ SAVE CURRENT AS" };
    juce::TextButton closeBtn { "X" };

    // Save inline bar
    bool saveFormOpen = false;
    juce::TextEditor saveNameEdit, saveDescEdit;
    juce::ComboBox saveCatBox;
    juce::TextButton saveConfirmBtn { "SAVE" };

    // Filter controls
    juce::TextEditor searchEdit;
    juce::TextButton tabAll { "ALL" }, tabFactory { "FACTORY" }, tabUser { "USER" };
    int sourceFilter = 0; // 0=all, 1=factory, 2=user
    juce::String selectedCategory { "ALL" };

    juce::Viewport catViewport, listViewport;
    juce::Component catContent, listContent;
    juce::OwnedArray<juce::TextButton> catButtons;
    juce::OwnedArray<juce::Component> rowWidgets;
    int totalFactory = 0, totalUser = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetBrowserOverlay)
};

} // namespace ashkar::ui

class AshkarSubGlueEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit AshkarSubGlueEditor(AshkarSubGlueProcessor&);
    ~AshkarSubGlueEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    enum class UiScale { Small, Medium, Large };

    void timerCallback() override;
    void syncActivationOverlay();
    void syncButtonStatesFromParams();
    void applyScale(UiScale scale);
    void stepPreset(int delta);
    void openPresetBrowser();

    AshkarSubGlueProcessor& processor;
    ashkar::ui::AshkarLookAndFeel lnf;
    UiScale currentScale = UiScale::Medium;

    // Header Ribbon
    juce::TextButton modeToggleBtn { "MODE: AUTO" };
    juce::TextButton prevPresetBtn { "<" };
    juce::TextButton presetCenterBtn { "SUB-GLUE PUNCH - DYNAMIC" };
    juce::TextButton nextPresetBtn { ">" };
    juce::TextButton scaleSBtn { "S" }, scaleMBtn { "M" }, scaleLBtn { "L" };
    juce::TextButton activeBypassBtn { "ACTIVE" };
    juce::TextButton licenseInfoBtn { "LICENSE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;

    // Transport & Gain Strip
    juce::TextButton routeStatusBtn { "INTERNAL BUS" };
    juce::TextButton monoOutBtn { "MONO OUT" };
    juce::TextButton autoAnalyzeBtn { "AUTO ANALYZE" };
    juce::TextButton resetBtn { "RESET" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoOutAtt;
    std::unique_ptr<ashkar::ui::LabeledKnob> kickBusKnob, bassBusKnob, inputGainKnob, outputGainKnob;

    // Auto Analysis Report Banner
    bool showReportBar = false;
    bool analysisWarning = false;
    juce::String analysisMessage;
    juce::TextButton closeReportBtn { "X" };

    // CRT + Metering
    std::unique_ptr<ashkar::ui::CrtAnalyzerPanel> crtPanel;

    // 5 Module Cards
    std::unique_ptr<ashkar::ui::ModuleCard> modA, modB, modC, modD, modE;

    // Module A Controls
    juce::TextButton detInternalBtn { "INTERNAL" }, detExtScBtn { "EXT SIDECHAIN" };
    juce::TextButton detAutoBtn { "AUTO" }, detManualBtn { "MANUAL" };
    juce::TextButton scSoloBtn { "LISTEN / SOLO SC" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> scSoloAtt;
    std::unique_ptr<ashkar::ui::LabeledKnob> sensKnob, threshKnob, scHpfKnob, scLpfKnob;

    // Module B Controls
    juce::TextButton duckNaturalBtn { "NATURAL" }, duckAggrBtn { "AGGRESSIVE" };
    juce::TextButton curveLinBtn { "LINEAR" }, curveLogBtn { "LOG" }, curveExpBtn { "EXP" }, curveSBtn { "S-CURVE" };
    std::unique_ptr<ashkar::ui::LabeledKnob> duckAmtKnob, duckAtkKnob, duckHoldKnob, duckRelKnob;
    ashkar::ui::DuckingCurveBox duckCurveBox;

    // Module C Controls
    std::unique_ptr<ashkar::ui::LabeledKnob> dynFocusKnob, dynDepthKnob, dynQKnob, dynXoverKnob;

    // Module D Controls
    juce::TextButton autoAlignBtn { "AUTO ALIGN PHASE" };
    juce::TextButton phaseAutoLockBtn { "AUTO LOCK" };
    juce::TextButton phaseInvertBtn { "INVERT 180" };
    juce::TextButton monoSubBtn { "SUB <90HZ MONO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> phaseAutoAtt, phaseInvAtt, monoSubAtt;
    std::unique_ptr<ashkar::ui::LabeledKnob> phaseDelayKnob;
    juce::String autoAlignStatusText { "AUTO READY" };

    // Module E Controls
    std::unique_ptr<ashkar::ui::LabeledKnob> satDriveKnob, harmonicsKnob, lowWeightKnob, transientKnob, glueCompKnob, glueMixKnob;

    // Layout cached rectangles for crisp paint() badges/borders
    juce::Rectangle<int> headerRect, stripRect, reportRect, modAContentRect, modBContentRect, modCContentRect, modDContentRect, modEContentRect;
    juce::Rectangle<int> brandPillRect, presetPillRect, scaleGroupRect, trigBandRect, phaseStatusRect;

    // Overlays
    std::unique_ptr<ashkar::ui::PresetBrowserOverlay> presetBrowserOverlay;
    std::unique_ptr<ashkar::ui::ActivationComponent> activationOverlay;
    std::unique_ptr<ashkar::ui::LicenseStatusComponent> licenseStatusOverlay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AshkarSubGlueEditor)
};
