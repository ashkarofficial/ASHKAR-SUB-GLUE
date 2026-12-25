#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace ashkar::ui {

static void setBtnVariant(juce::Button& b, const juce::String& variant, bool isToggle = false) {
    b.getProperties().set("variant", variant);
    b.setClickingTogglesState(isToggle);
}

// ============================================================================
// LabeledKnob
// ============================================================================
LabeledKnob::LabeledKnob(juce::AudioProcessorValueTreeState& apvts,
                         const juce::String& paramId,
                         const juce::String& labelText,
                         const juce::String& accent,
                         const juce::String& unitText,
                         int decimalPlaces,
                         float defaultVal,
                         bool isSmall)
    : smallStyle(isSmall) {
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, isSmall ? 52 : 60, isSmall ? 13 : 15);
    slider.setDoubleClickReturnValue(true, static_cast<double>(defaultVal));
    slider.getProperties().set("accent", accent);
    addAndMakeVisible(slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);

    const float minV = static_cast<float>(slider.getMinimum());
    slider.textFromValueFunction = [unitText, decimalPlaces, minV](double v) {
        juce::String s;
        if (v >= 0.0 && minV < 0.0f) s << "+";
        s << juce::String(v, decimalPlaces);
        if (unitText.isNotEmpty()) s << " " << unitText;
        return s;
    };
    slider.valueFromTextFunction = [](const juce::String& t) {
        return t.retainCharacters("-0123456789.").getDoubleValue();
    };
    slider.updateText();

    slider.onValueChange = [this] {
        if (syncingGuard) return;
        syncingGuard = true;
        if (onValueModified) onValueModified(static_cast<float>(slider.getValue()));
        syncingGuard = false;
    };

    nameLabel.setText(labelText.toUpperCase(), juce::dontSendNotification);
    nameLabel.setJustificationType(juce::Justification::centred);
    nameLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF2D1D12));
    nameLabel.setFont(AshkarLookAndFeel::makeDisplayFont(isSmall ? 9.5f : 10.5f, true));
    addAndMakeVisible(nameLabel);
}

void LabeledKnob::setEnabledState(bool shouldEnable) {
    if (isEnabled() == shouldEnable) return;
    setEnabled(shouldEnable);
    slider.setEnabled(shouldEnable);
    setAlpha(shouldEnable ? 1.0f : 0.45f);
}

void LabeledKnob::resized() {
    auto b = getLocalBounds();
    if (b.getWidth() < 8 || b.getHeight() < 8) return;
    const bool compact = smallStyle || (b.getHeight() < 74);
    const int lblH = juce::jmin(compact ? 11 : 13, b.getHeight());
    nameLabel.setFont(AshkarLookAndFeel::makeDisplayFont(compact ? 8.8f : 10.2f, true));
    nameLabel.setBounds(b.removeFromBottom(lblH));
    slider.setBounds(b);
}

// ============================================================================
// DuckingCurveBox
// ============================================================================
void DuckingCurveBox::updateState(float amtPct, float atkMs, float holdMs, float relMs,
                                  int curveIdx, bool aggressive, float liveEnvNorm, bool active) {
    amount = amtPct;
    attackMs = atkMs;
    holdMs = holdMs;
    releaseMs = relMs;
    curve = curveIdx;
    aggrMode = aggressive;
    liveEnv = juce::jlimit(0.0f, 1.0f, liveEnvNorm);
    isActive = active;
    repaint();
}

void DuckingCurveBox::paint(juce::Graphics& g) {
    const auto b = getLocalBounds().toFloat();
    if (b.getWidth() < 20.0f || b.getHeight() < 12.0f) return;
    g.setColour(juce::Colour(0xD8261810));
    g.fillRoundedRectangle(b, 8.0f);
    g.setColour(juce::Colour(0x45FFFFFF));
    g.drawRoundedRectangle(b.reduced(0.5f), 8.0f, 1.0f);

    auto leftCol = b.reduced(8.0f, 3.0f).removeFromLeft(68.0f);
    g.setColour(juce::Colour(0xFFE6B44C));
    g.setFont(AshkarLookAndFeel::makeMonoFont(9.0f, true));
    g.drawText("ENVELOPE", leftCol.removeFromTop(leftCol.getHeight() * 0.54f), juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xFF80ACA2));
    g.setFont(AshkarLookAndFeel::makeMonoFont(8.5f, false));
    const juce::String statusTxt = (isActive && liveEnv > 0.02f)
        ? ("ACTIVE " + juce::String(static_cast<int>(std::round(liveEnv * 100.0f))) + "%")
        : juce::String("READY");
    g.drawText(statusTxt, leftCol, juce::Justification::centredLeft);

    const auto plot = b.reduced(8.0f, 4.0f).withTrimmedLeft(72.0f);
    const float w = plot.getWidth();
    const float h = plot.getHeight();
    if (w < 20.0f || h < 10.0f) return;

    const float padX = plot.getX() + 4.0f;
    const float rightX = plot.getRight() - 4.0f;
    const float padY = plot.getY() + 3.0f;
    const float botY = plot.getBottom() - 3.0f;
    const float plotW = rightX - padX;
    const float depth = (amount * 0.01f) * juce::jmax(4.0f, botY - padY);

    // Baseline & floor reference
    g.setColour(juce::Colour(0x38E6B44C));
    g.drawHorizontalLine(static_cast<int>(padY), padX, rightX);
    g.setColour(juce::Colour(0x20E6B44C));
    g.drawHorizontalLine(static_cast<int>(botY), padX, rightX);

    const float atkX = padX + 8.0f + (attackMs / 50.0f) * (plotW * 0.11f);
    const float holdX = atkX + 8.0f + (holdMs / 150.0f) * (plotW * 0.20f);
    const float relEndX = juce::jmin(rightX - 2.0f, holdX + plotW * 0.11f + (releaseMs / 500.0f) * (plotW * 0.45f));

    juce::Path curvePath;
    curvePath.startNewSubPath(padX, padY);
    curvePath.lineTo(atkX, padY + depth);
    curvePath.lineTo(holdX, padY + depth);

    constexpr int steps = 20;
    for (int i = 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        float rec = t;
        if (curve == 1)      rec = std::log1p(t * 9.0f) / std::log1p(9.0f);
        else if (curve == 2) rec = (std::exp(t * 3.0f) - 1.0f) / (std::exp(3.0f) - 1.0f);
        else if (curve == 3) rec = t * t * (3.0f - 2.0f * t);
        if (aggrMode) rec = std::pow(rec, 1.35f);

        const float px = holdX + t * (relEndX - holdX);
        const float py = padY + depth * (1.0f - rec);
        curvePath.lineTo(px, py);
    }
    curvePath.lineTo(rightX, padY);

    g.setColour(juce::Colour(0xFFF0B949));
    g.strokePath(curvePath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (isActive && liveEnv > 0.01f) {
        const float liveY = padY + liveEnv * depth;
        g.setColour(juce::Colour(0x8C80ACA2));
        g.drawHorizontalLine(static_cast<int>(liveY), padX, rightX);
        g.setColour(juce::Colour(0xFFDE785A));
        g.fillEllipse(atkX - 3.2f, liveY - 3.2f, 6.4f, 6.4f);
        g.setColour(juce::Colour(0xFFFAF3E3));
        g.drawEllipse(atkX - 3.2f, liveY - 3.2f, 6.4f, 6.4f, 1.0f);
    }
}

// ============================================================================
// CrtAnalyzerPanel
// ============================================================================
CrtAnalyzerPanel::CrtAnalyzerPanel(AshkarSubGlueProcessor& p) : processor(p) {
    setBtnVariant(zoomLowBtn, "crt", false);
    setBtnVariant(zoomFullBtn, "crt", false);
    zoomLowBtn.setToggleState(true, juce::dontSendNotification);
    zoomFullBtn.setToggleState(false, juce::dontSendNotification);

    zoomLowBtn.onClick = [this] {
        zoomLowEnd = true;
        zoomLowBtn.setToggleState(true, juce::dontSendNotification);
        zoomFullBtn.setToggleState(false, juce::dontSendNotification);
        tickTelemetry();
    };
    zoomFullBtn.onClick = [this] {
        zoomLowEnd = false;
        zoomLowBtn.setToggleState(false, juce::dontSendNotification);
        zoomFullBtn.setToggleState(true, juce::dontSendNotification);
        tickTelemetry();
    };
    addAndMakeVisible(zoomLowBtn);
    addAndMakeVisible(zoomFullBtn);
}

void CrtAnalyzerPanel::tickTelemetry() {
    processor.getSignalAnalyzer().computeLiveSpectrum(specData, zoomLowEnd);
    inDb = processor.atomicInputDb.load(std::memory_order_relaxed);
    outDb = processor.atomicOutputDb.load(std::memory_order_relaxed);
    grDb = processor.atomicGainReductionDb.load(std::memory_order_relaxed);
    dynDb = processor.atomicDynEqReductionDb.load(std::memory_order_relaxed);
    corr = processor.atomicPhaseCorrelation.load(std::memory_order_relaxed);
    trigActive = processor.atomicTriggerActive.load(std::memory_order_relaxed);
    playing = processor.atomicSignalPlaying.load(std::memory_order_relaxed) || specData.signalActive;

    bypassed = *processor.apvts.getRawParameterValue("bypass") > 0.5f;
    scSolo = *processor.apvts.getRawParameterValue("sc_solo") > 0.5f;
    dynEqOn = *processor.apvts.getRawParameterValue("dyneq_enabled") > 0.5f;
    scHpf = *processor.apvts.getRawParameterValue("sc_hpf");
    scLpf = *processor.apvts.getRawParameterValue("sc_lpf");
    dynFocus = *processor.apvts.getRawParameterValue("dyn_focus");
    dynDepth = *processor.apvts.getRawParameterValue("dyn_depth");
    dynQ = *processor.apvts.getRawParameterValue("dyn_q");
    repaint();
}

void CrtAnalyzerPanel::resized() {
    auto b = getLocalBounds().toFloat().reduced(8.0f);
    const float meterW = juce::jlimit(118.0f, 166.0f, b.getWidth() * 0.175f);
    meterPanelBounds = b.removeFromRight(meterW);
    b.removeFromRight(8.0f);
    auto screenArea = b.reduced(11.0f);

    const int btnH = juce::jlimit(17, 21, static_cast<int>(screenArea.getHeight() * 0.11f));
    const int btnW1 = juce::jlimit(62, 74, static_cast<int>(screenArea.getWidth() * 0.105f));
    const int btnW2 = juce::jlimit(58, 70, static_cast<int>(screenArea.getWidth() * 0.098f));
    const int topY = static_cast<int>(screenArea.getY()) + 6;
    const int rightX = static_cast<int>(screenArea.getRight()) - 10;
    zoomFullBtn.setBounds(rightX - btnW2, topY, btnW2, btnH);
    zoomLowBtn.setBounds(rightX - btnW2 - 4 - btnW1, topY, btnW1, btnH);
}

void CrtAnalyzerPanel::drawMeterColumn(juce::Graphics& g, juce::Rectangle<float> area,
                                       const juce::String& lbl, float dbVal, float pct,
                                       juce::Colour fillCol, bool invert) const {
    const float labelH = 13.0f;
    const float valH = 13.0f;
    g.setColour(juce::Colour(0xFF24150B));
    g.setFont(AshkarLookAndFeel::makeDisplayFont(9.5f, true));
    g.drawText(lbl, area.removeFromTop(labelH), juce::Justification::centred);

    auto valArea = area.removeFromBottom(valH);
    g.setFont(AshkarLookAndFeel::makeMonoFont(9.0f, true));
    const juce::String dbStr = (dbVal <= -58.5f && !invert) ? juce::String("-inf")
                                                            : juce::String(dbVal, 1);
    g.drawText(dbStr, valArea, juce::Justification::centred);

    auto trackHost = area.reduced(2.0f, 3.0f);
    if (trackHost.getHeight() < 16.0f) return;

    // 5 scale tick marks flanking fader track
    g.setColour(juce::Colour(0x555D412C));
    for (int t = 0; t < 5; ++t) {
        const float ty = trackHost.getY() + (trackHost.getHeight() - 1.0f) * (static_cast<float>(t) / 4.0f);
        g.drawHorizontalLine(static_cast<int>(ty), trackHost.getX(), trackHost.getRight());
    }

    const float slotW = juce::jlimit(8.0f, 12.0f, trackHost.getWidth() * 0.34f);
    const auto slot = trackHost.withSizeKeepingCentre(slotW, trackHost.getHeight());

    g.setColour(juce::Colour(0xC02B1B11));
    g.fillRoundedRectangle(slot, slotW * 0.5f);
    g.setColour(juce::Colour(0x664A3321));
    g.drawRoundedRectangle(slot, slotW * 0.5f, 1.0f);

    const float norm = juce::jlimit(0.0f, 1.0f, pct);
    if (norm > 0.005f) {
        const float fh = slot.getHeight() * norm;
        const auto fillR = invert
            ? juce::Rectangle<float>(slot.getX() + 1.0f, slot.getY() + 1.0f, slot.getWidth() - 2.0f, juce::jmax(1.0f, fh - 1.0f))
            : juce::Rectangle<float>(slot.getX() + 1.0f, slot.getBottom() - fh, slot.getWidth() - 2.0f, juce::jmax(1.0f, fh - 1.0f));
        g.setColour(fillCol.withAlpha(0.92f));
        g.fillRoundedRectangle(fillR, (slotW - 2.0f) * 0.45f);
    }

    // Frosted white fader thumb cap
    const float thumbPct = invert ? juce::jmin(0.90f, norm) : juce::jmax(0.08f, 1.0f - norm);
    const float thumbY = trackHost.getY() + thumbPct * (trackHost.getHeight() - 8.0f);
    const auto thumbR = juce::Rectangle<float>(trackHost.getCentreX() - 9.0f, thumbY, 18.0f, 8.0f);
    g.setColour(juce::Colour(0xDBFFFFFF));
    g.fillRoundedRectangle(thumbR, 2.5f);
    g.setColour(juce::Colour(0x8C2D1D12));
    g.drawRoundedRectangle(thumbR, 2.5f, 0.9f);
    g.setColour(juce::Colour(0xCC3C281A));
    g.drawHorizontalLine(static_cast<int>(thumbR.getCentreY()), thumbR.getX() + 3.5f, thumbR.getRight() - 3.5f);
}

void CrtAnalyzerPanel::paint(juce::Graphics& g) {
    const auto outer = getLocalBounds().toFloat();
    if (outer.getWidth() < 24.0f || outer.getHeight() < 24.0f) return;

    // 1. Molded Smoked-Amber Timber TV Housing
    juce::ColourGradient houseGrad(juce::Colour(0xD69A6C4A), outer.getTopLeft(),
                                   juce::Colour(0xEB5C3B24), outer.getBottomRight(), false);
    houseGrad.addColour(0.5, juce::Colour(0xE07A5236));
    g.setGradientFill(houseGrad);
    g.fillRoundedRectangle(outer, 14.0f);
    g.setColour(juce::Colour(0x8C3E2718));
    g.drawRoundedRectangle(outer.reduced(0.5f), 14.0f, 1.0f);
    g.setColour(juce::Colour(0x66FFFFFF));
    g.drawRoundedRectangle(outer.reduced(1.4f), 13.0f, 1.0f);

    if (meterPanelBounds.getWidth() < 16.0f || meterPanelBounds.getHeight() < 16.0f) return;

    // 2. Left TV Frame + Bezel + Sunken Well + CRT Glass
    const auto tvZone = outer.reduced(8.0f).withRight(meterPanelBounds.getX() - 8.0f);
    if (tvZone.getWidth() <= 20.0f || tvZone.getHeight() <= 20.0f) return;
    juce::ColourGradient bezelGrad(juce::Colour(0xF0F4E4C6), tvZone.getTopLeft(),
                                   juce::Colour(0xECCCA97D), tvZone.getBottomRight(), false);
    g.setGradientFill(bezelGrad);
    g.fillRoundedRectangle(tvZone, 14.0f);
    g.setColour(juce::Colour(0x754B3421));
    g.drawRoundedRectangle(tvZone.reduced(0.5f), 14.0f, 1.0f);

    const auto wellZone = tvZone.reduced(5.0f);
    g.setColour(juce::Colour(0xE8321F12));
    g.fillRoundedRectangle(wellZone, 12.0f);
    g.setColour(juce::Colour(0xFF24140A));
    g.drawRoundedRectangle(wellZone.reduced(0.5f), 12.0f, 1.0f);

    const auto crt = wellZone.reduced(4.0f);
    const float crtW = crt.getWidth();
    const float crtH = crt.getHeight();
    if (crtW > 40.0f && crtH > 40.0f) {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clipPath;
        clipPath.addRoundedRectangle(crt, 14.0f);
        g.reduceClipRegion(clipPath);

        // Burnt-amber / mahogany phosphor glow
        juce::ColourGradient crtBg(juce::Colour(0xFF5A2F11), crt.getCentreX(), crt.getCentreY(),
                                   juce::Colour(0xFF0C0502), crt.getX(), crt.getY(), true);
        crtBg.addColour(0.50, juce::Colour(0xFF2E1607));
        crtBg.addColour(0.84, juce::Colour(0xFF170B03));
        g.setGradientFill(crtBg);
        g.fillRect(crt);

        const float padTop = 28.0f;
        const float padBot = 22.0f;
        const float plotH = juce::jmax(10.0f, crtH - padTop - padBot);
        const float plotTop = crt.getY() + padTop;
        const float plotBot = crt.getBottom() - padBot;

        const float minHz = 20.0f;
        const float maxHz = zoomLowEnd ? 400.0f : 18000.0f;
        auto freqToX = [&](float hz) {
            const float clamped = juce::jlimit(minHz, maxHz, hz);
            const float t = std::log10(clamped / minHz) / std::log10(maxHz / minHz);
            return crt.getX() + t * crtW;
        };
        auto dbToY = [&](float db) {
            const float norm = juce::jlimit(0.0f, 1.0f, (db + 96.0f) / 92.0f);
            return plotBot - norm * plotH;
        };

        // Grid lines + frequency markers
        const std::vector<float> freqs = zoomLowEnd
            ? std::vector<float>{ 25.0f, 40.0f, 60.0f, 80.0f, 100.0f, 150.0f, 200.0f, 300.0f }
            : std::vector<float>{ 30.0f, 60.0f, 120.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 5000.0f, 10000.0f };

        g.setFont(AshkarLookAndFeel::makeMonoFont(9.0f, false));
        for (float f : freqs) {
            const float x = freqToX(f);
            g.setColour(juce::Colour(0x2EEBA544));
            g.drawVerticalLine(static_cast<int>(x), plotTop, plotBot);
            const juce::String lbl = (f >= 1000.0f) ? (juce::String(f / 1000.0f, 1).replace(".0", "") + "k")
                                                    : juce::String(static_cast<int>(f));
            g.setColour(juce::Colour(0x88EBA544));
            g.drawText(lbl, static_cast<int>(x) + 3, static_cast<int>(plotBot) - 13, 30, 12, juce::Justification::centredLeft);
        }

        g.setColour(juce::Colour(0x26EBA544));
        for (int r = 1; r <= 3; ++r) {
            const float y = plotTop + (plotH * static_cast<float>(r)) / 4.0f;
            g.drawHorizontalLine(static_cast<int>(y), crt.getX(), crt.getRight());
        }

        // SC Trigger Filter Band highlight
        const float scX1 = freqToX(scHpf);
        const float scX2 = freqToX(scLpf);
        g.setColour(scSolo ? juce::Colour(0x2AED1C24) : juce::Colour(0x1680ACA2));
        g.fillRect(scX1, plotTop, juce::jmax(2.0f, scX2 - scX1), plotH);
        g.setColour(scSolo ? juce::Colour(0xB3ED1C24) : juce::Colour(0x6E80ACA2));
        const float dashes[] = { 4.0f, 3.0f };
        g.drawDashedLine(juce::Line<float>(scX1, plotTop, scX1, plotBot), dashes, 2, 1.1f);
        g.drawDashedLine(juce::Line<float>(scX2, plotTop, scX2, plotBot), dashes, 2, 1.1f);

        // Conflict highlight glow
        if (!bypassed && playing && specData.conflictSeverity > 0.12f) {
            const float cx = freqToX(specData.conflictHz);
            const float bw = 34.0f;
            juce::ColourGradient cg(juce::Colour(0xFFDE785A).withAlpha(0.28f * specData.conflictSeverity),
                                    cx, plotTop + plotH * 0.65f,
                                    juce::Colour(0x00DE785A),
                                    cx + bw, plotTop + plotH * 0.65f, true);
            g.setGradientFill(cg);
            g.fillRect(cx - bw, plotTop, bw * 2.0f, plotH);
        }

        // Live spectra (Bass Post bars + Combined cream trace + Kick Ref coral line)
        if (playing) {
            constexpr int numPts = ashkar::dsp::LiveSpectrumData::kPoints;
            const float colW = crtW / static_cast<float>(numPts);
            for (int c = 0; c < numPts; ++c) {
                const float y = dbToY(specData.bassDb[c]);
                const float barH = juce::jmax(0.0f, plotBot - y);
                if (barH > 1.0f) {
                    const float x = crt.getX() + static_cast<float>(c) * colW + 0.5f;
                    const float w = juce::jmax(1.2f, colW - 1.2f);
                    g.setColour(juce::Colour(0x4DEBA638));
                    g.fillRect(x, y, w, barH);
                    g.setColour(juce::Colour(0xFFF2B441));
                    g.fillRect(x, y, w, 2.0f);
                }
            }

            juce::Path combPath, kickPath;
            for (int c = 0; c < numPts; ++c) {
                const float x = crt.getX() + (static_cast<float>(c) / static_cast<float>(numPts - 1)) * crtW;
                const float yc = dbToY(specData.combinedDb[c]);
                const float yk = dbToY(specData.kickDb[c]);
                if (c == 0) { combPath.startNewSubPath(x, yc); kickPath.startNewSubPath(x, yk); }
                else { combPath.lineTo(x, yc); kickPath.lineTo(x, yk); }
            }
            g.setColour(juce::Colour(0x70FAF3E3));
            g.strokePath(combPath, juce::PathStrokeType(1.3f));
            g.setColour(juce::Colour(0xFFD96838));
            g.strokePath(kickPath, juce::PathStrokeType(2.0f));
        }

        // Dynamic EQ Notch Curve
        if (dynEqOn && !bypassed) {
            const float midY = plotTop + plotH * 0.22f;
            const float dipPx = (dynDb / 24.0f) * (plotH * 0.55f);
            const float previewPx = juce::jmax(dipPx, (dynDepth / 24.0f) * (plotH * 0.18f));
            const float activeDip = playing ? dipPx : previewPx;

            juce::Path notchPath;
            for (int px = 0; px <= static_cast<int>(crtW); px += 4) {
                const float t = static_cast<float>(px) / crtW;
                const float hz = minHz * std::pow(maxHz / minHz, t);
                const float octDist = std::log2(hz / juce::jmax(20.0f, dynFocus));
                const float bell = std::exp(-std::pow(octDist * dynQ * 1.4f, 2.0f));
                const float py = midY + bell * activeDip;
                if (px == 0) notchPath.startNewSubPath(crt.getX() + static_cast<float>(px), py);
                else notchPath.lineTo(crt.getX() + static_cast<float>(px), py);
            }
            g.setColour(playing ? juce::Colour(0xFF80ACA2) : juce::Colour(0xFFFFA931));
            g.strokePath(notchPath, juce::PathStrokeType(2.2f));

            const float fx = freqToX(dynFocus);
            const float fy = midY + activeDip;
            g.setColour(playing ? juce::Colour(0xFF80ACA2) : juce::Colour(0xFFFFD35C));
            g.fillEllipse(fx - 3.6f, fy - 3.6f, 7.2f, 7.2f);
        }

        // Scanline horizontal CRT overlay + glass vignette & corner glare
        g.setColour(juce::Colour(0x30000000));
        for (int sy = static_cast<int>(crt.getY()); sy < static_cast<int>(crt.getBottom()); sy += 2) {
            g.drawHorizontalLine(sy, crt.getX(), crt.getRight());
        }
        juce::ColourGradient topSheen(juce::Colour(0x28FFF2DC), crt.getCentreX(), crt.getY(),
                                      juce::Colour(0x00FFF2DC), crt.getCentreX(), crt.getY() + 26.0f, false);
        g.setGradientFill(topSheen);
        g.fillRect(crt.getX(), crt.getY(), crtW, 26.0f);

        // Top HUD text
        const juce::String trigState = bypassed ? "BYPASSED" : (trigActive ? "LOCKED" : "IDLE");
        juce::String hud = "LOW-END CRT ANALYZER  |  SC TRIG: " + trigState;
        if (!bypassed && playing && specData.conflictSeverity > 0.15f)
            hud << "  ·  CONFLICT " << juce::String(static_cast<int>(std::round(specData.conflictHz))) << "Hz";
        if (scSolo)
            hud << "  [SC SOLO]";

        g.setColour(juce::Colour(0xFFE8AD4F));
        g.setFont(AshkarLookAndFeel::makeMonoFont(9.5f, true));
        g.drawText(hud, static_cast<int>(crt.getX()) + 10, static_cast<int>(crt.getY()) + 5,
                   static_cast<int>(crtW) - 160, 18, juce::Justification::centredLeft);

        // Bottom Legend & GR / DYN Readout
        const int legY = static_cast<int>(crt.getBottom()) - 17;
        int lx = static_cast<int>(crt.getX()) + 10;
        auto drawLegendItem = [&](juce::Colour col, const juce::String& name, bool box) {
            g.setColour(col);
            if (box) g.fillRect(lx, legY + 4, 7, 7);
            else g.fillRect(lx, legY + 6, 8, 2);
            lx += 11;
            g.setColour(juce::Colour(0xE0E5B261));
            g.setFont(AshkarLookAndFeel::makeMonoFont(8.8f, false));
            const int tw = 78;
            g.drawText(name, lx, legY, tw, 14, juce::Justification::centredLeft);
            lx += static_cast<int>(name.length() * 5.6f) + 12;
        };
        drawLegendItem(juce::Colour(0xFFE69D38), "BASS POST", true);
        drawLegendItem(juce::Colour(0xFFD45F3E), "KICK REF", false);
        drawLegendItem(juce::Colour(0xB3FAF3E3), "COMBINED", false);
        drawLegendItem(juce::Colour(0xFF80ACA2), "SC BAND / DYN EQ", false);

        g.setColour(juce::Colour(0xFFE5B261));
        g.setFont(AshkarLookAndFeel::makeMonoFont(9.0f, true));
        const juce::String rd = "GR: -" + juce::String(grDb, 1) + " dB  ·  DYN: -" + juce::String(dynDb, 1) + " dB";
        g.drawText(rd, static_cast<int>(crt.getRight()) - 190, legY, 180, 14, juce::Justification::centredRight);
    }

    // 3. Right Frosted Glass Fader Metering Panel
    AshkarLookAndFeel::drawPanelSurface(g, meterPanelBounds, 11.0f);
    auto mp = meterPanelBounds.reduced(7.0f, 6.0f);
    auto corrArea = mp.removeFromBottom(36.0f);

    const float colW = mp.getWidth() / 3.0f;
    const float inPct = juce::jlimit(0.0f, 1.0f, (inDb + 60.0f) / 60.0f);
    const float grPct = juce::jlimit(0.0f, 1.0f, grDb / 24.0f);
    const float outPct = juce::jlimit(0.0f, 1.0f, (outDb + 60.0f) / 60.0f);

    drawMeterColumn(g, mp.removeFromLeft(colW), "IN", inDb, inPct, juce::Colour(0xFFE6B44C), false);
    drawMeterColumn(g, mp.removeFromLeft(colW), "GR", -grDb, grPct, juce::Colour(0xFFDE785A), true);
    drawMeterColumn(g, mp, "OUT", outDb, outPct, juce::Colour(0xFF5D968F), false);

    // Phase Correlation Bar (-1 to +1)
    g.setColour(juce::Colour(0x406A4C36));
    g.drawHorizontalLine(static_cast<int>(corrArea.getY()), corrArea.getX(), corrArea.getRight());
    auto corrHead = corrArea.removeFromTop(12.0f);
    g.setColour(juce::Colour(0xFF24150B));
    g.setFont(AshkarLookAndFeel::makeDisplayFont(8.5f, true));
    g.drawText("PHASE CORR", corrHead, juce::Justification::centredLeft);
    g.setFont(AshkarLookAndFeel::makeMonoFont(8.5f, true));
    g.drawText((corr >= 0.0f ? "+" : "") + juce::String(corr, 2), corrHead, juce::Justification::centredRight);

    auto barR = corrArea.removeFromTop(11.0f).reduced(0.0f, 0.5f);
    g.setColour(juce::Colour(0xC02E1D13));
    g.fillRoundedRectangle(barR, barR.getHeight() * 0.5f);
    g.setColour(juce::Colour(0xB3FAF3E3));
    g.drawVerticalLine(static_cast<int>(barR.getCentreX()), barR.getY() + 1.0f, barR.getBottom() - 1.0f);

    const float cNorm = juce::jlimit(0.05f, 0.95f, (corr + 1.0f) * 0.5f);
    const juce::Colour cCol = (corr >= 0.35f) ? juce::Colour(0xFF5D968F)
                            : (corr >= -0.05f) ? juce::Colour(0xFFE6B44C)
                                               : juce::Colour(0xFFDE785A);
    const float thumbX = barR.getX() + cNorm * (barR.getWidth() - 9.0f);
    g.setColour(cCol);
    g.fillRoundedRectangle(thumbX, barR.getY() + 1.5f, 9.0f, barR.getHeight() - 3.0f, 4.0f);
    g.setColour(juce::Colour(0xE6FFFFFF));
    g.drawRoundedRectangle(thumbX, barR.getY() + 1.5f, 9.0f, barR.getHeight() - 3.0f, 4.0f, 0.9f);

    g.setFont(AshkarLookAndFeel::makeMonoFont(7.8f, true));
    g.setColour(juce::Colour(0xFFB84128));
    g.drawText("-1", corrArea, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xFF4A3321));
    g.drawText("0", corrArea, juce::Justification::centred);
    g.setColour(juce::Colour(0xFF2F6A64));
    g.drawText("+1", corrArea, juce::Justification::centredRight);
}

// ============================================================================
// ModuleCard
// ============================================================================
ModuleCard::ModuleCard(const juce::String& titleText,
                       const juce::String& subtitleText,
                       HeaderTheme themeType,
                       juce::AudioProcessorValueTreeState& apvts,
                       const juce::String& toggleParamId)
    : title(titleText), subtitle(subtitleText), theme(themeType) {
    setBtnVariant(powerBtn, "modToggle", true);
    powerBtn.onClick = [this] { setModuleActive(powerBtn.getToggleState()); };
    addAndMakeVisible(powerBtn);
    powerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, toggleParamId, powerBtn);
    setModuleActive(powerBtn.getToggleState());
}

void ModuleCard::setModuleActive(bool on) {
    const juce::String targetTxt = on ? "ON" : "OFF";
    if (isOn == on && powerBtn.getButtonText() == targetTxt) return;
    isOn = on;
    powerBtn.setButtonText(targetTxt);
    repaint();
}

void ModuleCard::resized() {
    auto b = getLocalBounds();
    if (b.getWidth() < 16 || b.getHeight() < 16) {
        bodyArea = {};
        return;
    }
    headerH = juce::jlimit(31, 40, static_cast<int>(static_cast<float>(b.getHeight()) * 0.21f));
    auto head = b.removeFromTop(headerH);
    powerBtn.setBounds(head.removeFromRight(42).reduced(4, 7));
    bodyArea = b.reduced(8, 6);
}

void ModuleCard::paint(juce::Graphics& g) {
    const auto b = getLocalBounds().toFloat();
    if (b.getWidth() < 8.0f || b.getHeight() < 8.0f) return;
    AshkarLookAndFeel::drawPanelSurface(g, b, 11.0f);

    const auto head = b.withHeight(static_cast<float>(headerH));
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(b.reduced(0.5f), 11.0f);
        g.reduceClipRegion(clip);

        if (theme == HeaderTheme::Teal) {
            g.setColour(juce::Colour(0xD25D968F));
            g.fillRect(head);
        } else if (theme == HeaderTheme::Amber) {
            g.setColour(juce::Colour(0xD8E6B44C));
            g.fillRect(head);
        } else if (theme == HeaderTheme::Coral) {
            g.setColour(juce::Colour(0xD6DE785A));
            g.fillRect(head);
        } else {
            // Module E Tri-Color Split Header (Teal -> Coral -> Amber)
            g.setColour(juce::Colour(0xD45D968F));
            g.fillRect(head.withWidth(head.getWidth() * 0.56f));
            g.setColour(juce::Colour(0xD4DE785A));
            g.fillRect(head.withX(head.getX() + head.getWidth() * 0.54f).withWidth(head.getWidth() * 0.26f));
            g.setColour(juce::Colour(0xDCE6B44C));
            g.fillRect(head.withX(head.getX() + head.getWidth() * 0.78f).withRight(head.getRight()));
        }
        g.setColour(juce::Colour(0x66FFFFFF));
        g.drawHorizontalLine(static_cast<int>(head.getBottom()), head.getX(), head.getRight());
    }

    // Status LED dot
    const float dotR = 3.2f;
    const float dotX = head.getX() + 10.0f;
    const float dotY = head.getY() + static_cast<float>(headerH) * 0.34f;
    g.setColour(isOn ? juce::Colour(0xFFF6F0E2) : juce::Colour(0x702D1D12));
    g.fillEllipse(dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);

    const bool darkText = (theme == HeaderTheme::Amber);
    g.setColour(darkText ? juce::Colour(0xFF241409) : juce::Colour(0xFFFFFFFF));
    g.setFont(AshkarLookAndFeel::makeDisplayFont(headerH >= 36 ? 10.8f : 9.4f, true));
    const int txtLeft = static_cast<int>(dotX + 9.0f);
    const int txtW = juce::jmax(40, powerBtn.getX() - txtLeft - 4);
    g.drawFittedText(title.toUpperCase(), txtLeft, static_cast<int>(head.getY()) + 3, txtW, headerH / 2, juce::Justification::centredLeft, 1);

    g.setColour(darkText ? juce::Colour(0xE63A2618) : juce::Colour(0xF0FAF3E3));
    g.setFont(AshkarLookAndFeel::makeDisplayFont(headerH >= 36 ? 9.0f : 8.0f, false));
    g.drawFittedText(subtitle, txtLeft, static_cast<int>(head.getY()) + headerH / 2 - 1, txtW, headerH / 2 - 2, juce::Justification::centredLeft, 1);
}

// ============================================================================
// PresetBrowserOverlay
// ============================================================================
PresetBrowserOverlay::PresetBrowserOverlay(AshkarSubGlueProcessor& p,
                                           std::function<void()> onPresetApplied,
                                           std::function<void()> onCloseRequested)
    : processor(p), onApplied(std::move(onPresetApplied)), onClose(std::move(onCloseRequested)) {
    setBtnVariant(saveToggleBtn, "modalGold");
    saveToggleBtn.onClick = [this] {
        saveFormOpen = !saveFormOpen;
        saveNameEdit.setVisible(saveFormOpen);
        saveCatBox.setVisible(saveFormOpen);
        saveDescEdit.setVisible(saveFormOpen);
        saveConfirmBtn.setVisible(saveFormOpen);
        resized();
    };
    addAndMakeVisible(saveToggleBtn);

    setBtnVariant(closeBtn, "modalDark");
    juce::Component::SafePointer<PresetBrowserOverlay> safeSelf(this);
    closeBtn.onClick = [safeSelf] {
        juce::MessageManager::callAsync([safeSelf] {
            if (safeSelf) safeSelf->triggerClose();
        });
    };
    addAndMakeVisible(closeBtn);

    saveNameEdit.setTextToShowWhenEmpty("Preset name...", juce::Colour(0x88F2EAD3));
    saveDescEdit.setTextToShowWhenEmpty("Notes (optional)...", juce::Colour(0x88F2EAD3));
    int cid = 1;
    for (const auto& cat : processor.getPresetManager().getGenreCategories()) {
        saveCatBox.addItem(cat, cid++);
    }
    saveCatBox.setSelectedId(cid - 1, juce::dontSendNotification);
    setBtnVariant(saveConfirmBtn, "teal", true);
    saveConfirmBtn.onClick = [this] {
        const auto nm = saveNameEdit.getText().trim();
        if (nm.isEmpty()) return;
        const auto cat = saveCatBox.getText().isNotEmpty() ? saveCatBox.getText() : juce::String("GENERAL PURPOSE");
        const auto desc = saveDescEdit.getText().trim();
        if (processor.getPresetManager().saveUserPreset(nm, cat, desc)) {
            processor.loadUserPreset(nm);
            saveNameEdit.clear();
            saveDescEdit.clear();
            saveFormOpen = false;
            saveNameEdit.setVisible(false);
            saveCatBox.setVisible(false);
            saveDescEdit.setVisible(false);
            saveConfirmBtn.setVisible(false);
            refreshList();
            if (onApplied) onApplied();
            resized();
        }
    };
    addChildComponent(saveNameEdit);
    addChildComponent(saveCatBox);
    addChildComponent(saveDescEdit);
    addChildComponent(saveConfirmBtn);

    searchEdit.setTextToShowWhenEmpty("Search presets or low-end style...", juce::Colour(0x88F2EAD3));
    searchEdit.onTextChange = [this] { refreshList(); };
    addAndMakeVisible(searchEdit);

    setBtnVariant(tabAll, "modalDark", false);
    setBtnVariant(tabFactory, "modalDark", false);
    setBtnVariant(tabUser, "modalDark", false);
    tabAll.setToggleState(true, juce::dontSendNotification);
    auto setTab = [this](int idx) {
        sourceFilter = idx;
        tabAll.setToggleState(idx == 0, juce::dontSendNotification);
        tabFactory.setToggleState(idx == 1, juce::dontSendNotification);
        tabUser.setToggleState(idx == 2, juce::dontSendNotification);
        refreshList();
    };
    tabAll.onClick = [setTab] { setTab(0); };
    tabFactory.onClick = [setTab] { setTab(1); };
    tabUser.onClick = [setTab] { setTab(2); };
    addAndMakeVisible(tabAll);
    addAndMakeVisible(tabFactory);
    addAndMakeVisible(tabUser);

    catViewport.setViewedComponent(&catContent, false);
    catViewport.setScrollBarsShown(true, false);
    addAndMakeVisible(catViewport);

    listViewport.setViewedComponent(&listContent, false);
    listViewport.setScrollBarsShown(true, false);
    addAndMakeVisible(listViewport);

    refreshList();
}

void PresetBrowserOverlay::refreshList() {
    const auto& factory = processor.getPresetManager().getFactorySpecs();
    const auto userList = processor.getPresetManager().listUserPresets();
    totalFactory = static_cast<int>(factory.size());
    totalUser = static_cast<int>(userList.size());

    std::vector<Entry> allEntries;
    if (sourceFilter == 0 || sourceFilter == 2) {
        for (const auto& u : userList) {
            allEntries.push_back({ true, u.id, u.name, u.category, u.description,
                                   u.duckAmount, u.releaseMs, u.dynFocusHz, u.dynDepthDb, u.satDrive });
        }
    }
    if (sourceFilter == 0 || sourceFilter == 1) {
        for (const auto& f : factory) {
            allEntries.push_back({ false, f.id, f.name, f.category, f.description,
                                   f.duckAmount, f.releaseMs, f.dynFocusHz, f.dynDepthDb, f.satDrive });
        }
    }

    // Category buttons
    catContent.removeAllChildren();
    catButtons.clear();
    juce::Component::SafePointer<PresetBrowserOverlay> safeBrowser(this);
    auto addCatBtn = [this, safeBrowser](const juce::String& labelText, const juce::String& catKey) {
        auto* btn = new juce::TextButton(labelText);
        setBtnVariant(*btn, "genreCat", false);
        btn->setToggleState(selectedCategory == catKey, juce::dontSendNotification);
        btn->onClick = [safeBrowser, catKey] {
            juce::MessageManager::callAsync([safeBrowser, catKey] {
                if (safeBrowser) {
                    safeBrowser->selectedCategory = catKey;
                    safeBrowser->refreshList();
                }
            });
        };
        catContent.addAndMakeVisible(btn);
        catButtons.add(btn);
    };
    addCatBtn("ALL GENRES (" + juce::String(totalFactory + totalUser) + ")", "ALL");
    for (const auto& cat : processor.getPresetManager().getGenreCategories()) {
        int count = 0;
        for (const auto& f : factory) if (cat == f.category) ++count;
        for (const auto& u : userList) if (cat == u.category) ++count;
        addCatBtn(cat + " (" + juce::String(count) + ")", cat);
    }

    struct PresetRowWidget : public juce::Component {
        PresetRowWidget(PresetBrowserOverlay& own, AshkarSubGlueProcessor& proc, const Entry& e, bool isActive)
            : owner(own), safeOwner(&own), processor(proc), entry(e), active(isActive) {
            setBtnVariant(loadBtn, "modalGold");
            loadBtn.setButtonText(active ? "LOADED" : "LOAD");
            loadBtn.onClick = [this] {
                if (entry.isUser) processor.loadUserPreset(entry.name);
                else processor.loadFactoryPreset(entry.id);
                auto s = safeOwner;
                juce::MessageManager::callAsync([s] {
                    if (s) {
                        s->triggerApplied();
                        s->triggerClose();
                    }
                });
            };
            addAndMakeVisible(loadBtn);

            setBtnVariant(dupBtn, "modalDark");
            dupBtn.onClick = [this] {
                if (entry.isUser) processor.loadUserPreset(entry.name);
                else processor.loadFactoryPreset(entry.id);
                processor.getPresetManager().saveUserPreset(entry.name + " Copy", entry.category, entry.description);
                auto s = safeOwner;
                juce::MessageManager::callAsync([s] {
                    if (s) {
                        s->refreshList();
                        s->triggerApplied();
                    }
                });
            };
            addAndMakeVisible(dupBtn);

            if (entry.isUser) {
                setBtnVariant(delBtn, "modalRed");
                delBtn.onClick = [this] {
                    processor.getPresetManager().deleteUserPreset(entry.name);
                    auto s = safeOwner;
                    juce::MessageManager::callAsync([s] {
                        if (s) s->refreshList();
                    });
                };
                addAndMakeVisible(delBtn);
            }
        }

        void paint(juce::Graphics& g) override {
            const auto r = getLocalBounds().toFloat().reduced(1.0f);
            g.setColour(active ? juce::Colour(0x90234A4B) : juce::Colour(0xFF18171E));
            g.fillRoundedRectangle(r, 8.0f);
            g.setColour(active ? juce::Colour(0xFFF5C531) : juce::Colour(0x30F2D694));
            g.drawRoundedRectangle(r, 8.0f, active ? 1.4f : 1.0f);

            const int leftPad = 10;
            const int textRight = loadBtn.getX() - 8;
            const int textW = juce::jmax(60, textRight - leftPad);

            g.setColour(juce::Colour(0xFFF2D694));
            g.setFont(AshkarLookAndFeel::makeDisplayFont(12.0f, true));
            const juce::String titleLine = entry.name + "   ·   " + entry.category + (entry.isUser ? " · USER" : "");
            g.drawFittedText(titleLine, leftPad, 6, textW, 16, juce::Justification::centredLeft, 1);

            g.setColour(juce::Colour(0xBBF2EAD3));
            g.setFont(AshkarLookAndFeel::makeDisplayFont(10.0f, false));
            g.drawFittedText(entry.description, leftPad, 23, textW, 14, juce::Justification::centredLeft, 1);

            g.setColour(juce::Colour(0xCCF5C531));
            g.setFont(AshkarLookAndFeel::makeMonoFont(9.5f, false));
            const juce::String specsLine = "Duck " + juce::String(entry.duckAmount, 0) + "% (" +
                                           juce::String(entry.releaseMs, 0) + "ms) · DynEQ " +
                                           juce::String(entry.dynFocusHz, 0) + "Hz (-" +
                                           juce::String(entry.dynDepthDb, 1) + "dB) · Sat " +
                                           juce::String(entry.satDrive, 0) + "%";
            g.drawFittedText(specsLine, leftPad, 39, textW, 14, juce::Justification::centredLeft, 1);
        }

        void resized() override {
            if (getWidth() < 40 || getHeight() < 20) return;
            auto r = getLocalBounds().reduced(8, 12);
            if (entry.isUser) {
                delBtn.setBounds(r.removeFromRight(40));
                r.removeFromRight(4);
            }
            dupBtn.setBounds(r.removeFromRight(42));
            r.removeFromRight(4);
            loadBtn.setBounds(r.removeFromRight(64));
        }

        PresetBrowserOverlay& owner;
        juce::Component::SafePointer<PresetBrowserOverlay> safeOwner;
        AshkarSubGlueProcessor& processor;
        Entry entry;
        bool active = false;
        juce::TextButton loadBtn { "LOAD" }, dupBtn { "DUP" }, delBtn { "DEL" };
    };

    listContent.removeAllChildren();
    rowWidgets.clear();
    const juce::String q = searchEdit.getText().trim().toLowerCase();
    const juce::String activeId = processor.getActivePresetId();
    for (const auto& e : allEntries) {
        if (selectedCategory != "ALL" && e.category != selectedCategory) continue;
        if (q.isNotEmpty() &&
            !e.name.toLowerCase().contains(q) &&
            !e.category.toLowerCase().contains(q) &&
            !e.description.toLowerCase().contains(q)) {
            continue;
        }
        auto* row = new PresetRowWidget(*this, processor, e, e.id == activeId);
        listContent.addAndMakeVisible(row);
        rowWidgets.add(row);
    }

    resized();
    repaint();
}

void PresetBrowserOverlay::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0x9E000000));
    if (getWidth() < 80 || getHeight() < 80) return;
    const auto modal = getLocalBounds().reduced(juce::jmax(28, getWidth() / 10),
                                                 juce::jmax(28, getHeight() / 10)).toFloat();
    if (modal.isEmpty()) return;
    g.setColour(juce::Colour(0xEB1F1E26));
    g.fillRoundedRectangle(modal, 12.0f);
    g.setColour(juce::Colour(0x88C4342D));
    g.drawRoundedRectangle(modal, 12.0f, 1.5f);

    const auto hdr = modal.withHeight(38.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(modal, 12.0f);
        g.reduceClipRegion(clip);
        g.setColour(juce::Colour(0xD8C4342D));
        g.fillRect(hdr);
    }
    g.setColour(juce::Colour(0xFFFAF3E3));
    g.setFont(AshkarLookAndFeel::makeDisplayFont(12.5f, true));
    g.drawText("ASHKAR SUB-GLUE PRESET LIBRARY", static_cast<int>(hdr.getX()) + 14,
               static_cast<int>(hdr.getY()), 260, 38, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xFFF2D694));
    g.setFont(AshkarLookAndFeel::makeMonoFont(10.5f, false));
    g.drawText(juce::String(totalFactory) + " Factory · " + juce::String(totalUser) + " User",
               static_cast<int>(hdr.getX()) + 276, static_cast<int>(hdr.getY()), 160, 38,
               juce::Justification::centredLeft);
}

void PresetBrowserOverlay::resized() {
    if (getWidth() < 80 || getHeight() < 80) return;
    auto modal = getLocalBounds().reduced(juce::jmax(28, getWidth() / 10),
                                          juce::jmax(28, getHeight() / 10));
    auto hdr = modal.removeFromTop(38);
    closeBtn.setBounds(hdr.removeFromRight(36).reduced(5, 7));
    saveToggleBtn.setBounds(hdr.removeFromRight(142).reduced(4, 7));

    if (saveFormOpen) {
        auto bar = modal.removeFromTop(38).reduced(8, 5);
        saveConfirmBtn.setBounds(bar.removeFromRight(68));
        bar.removeFromRight(6);
        saveDescEdit.setBounds(bar.removeFromRight(juce::jmax(40, bar.getWidth() / 3)));
        bar.removeFromRight(6);
        saveCatBox.setBounds(bar.removeFromRight(160));
        bar.removeFromRight(6);
        saveNameEdit.setBounds(bar);
    }

    auto leftCol = modal.removeFromLeft(175).reduced(4);
    catViewport.setBounds(leftCol);
    const int catW = juce::jmax(140, leftCol.getWidth() - 12);
    int cy = 2;
    for (auto* btn : catButtons) {
        btn->setBounds(2, cy, catW, 24);
        cy += 25;
    }
    catContent.setSize(catW + 4, juce::jmax(leftCol.getHeight(), cy));

    auto filterBar = modal.removeFromTop(36).reduced(6, 5);
    tabUser.setBounds(filterBar.removeFromRight(58));
    filterBar.removeFromRight(4);
    tabFactory.setBounds(filterBar.removeFromRight(68));
    filterBar.removeFromRight(4);
    tabAll.setBounds(filterBar.removeFromRight(48));
    filterBar.removeFromRight(8);
    searchEdit.setBounds(filterBar);

    listViewport.setBounds(modal.reduced(4));
    const int rowW = juce::jmax(240, listViewport.getWidth() - 14);
    int ry = 2;
    for (auto* row : rowWidgets) {
        row->setBounds(2, ry, rowW, 58);
        ry += 62;
    }
    listContent.setSize(rowW + 4, juce::jmax(listViewport.getHeight(), ry));
}

} // namespace ashkar::ui

// ============================================================================
// AshkarSubGlueEditor
// ============================================================================
AshkarSubGlueEditor::AshkarSubGlueEditor(AshkarSubGlueProcessor& p)
    : AudioProcessorEditor(&p), processor(p) {
    setLookAndFeel(&lnf);

    auto makeKnob = [this](const juce::String& pid, const juce::String& lbl,
                           const juce::String& acc, const juce::String& unit,
                           int dec, float def, bool small) {
        auto k = std::make_unique<ashkar::ui::LabeledKnob>(processor.apvts, pid, lbl, acc, unit, dec, def, small);
        addAndMakeVisible(*k);
        return k;
    };

    // Header Controls
    ashkar::ui::setBtnVariant(modeToggleBtn, "sand", false);
    modeToggleBtn.onClick = [this] {
        processor.switchMode(!processor.isCurrentAutoMode());
        syncButtonStatesFromParams();
    };
    addAndMakeVisible(modeToggleBtn);

    ashkar::ui::setBtnVariant(prevPresetBtn, "transparent");
    ashkar::ui::setBtnVariant(presetCenterBtn, "transparent");
    ashkar::ui::setBtnVariant(nextPresetBtn, "transparent");
    prevPresetBtn.onClick = [this] { stepPreset(-1); };
    nextPresetBtn.onClick = [this] { stepPreset(1); };
    presetCenterBtn.onClick = [this] { openPresetBrowser(); };
    addAndMakeVisible(prevPresetBtn);
    addAndMakeVisible(presetCenterBtn);
    addAndMakeVisible(nextPresetBtn);

    ashkar::ui::setBtnVariant(scaleSBtn, "dark");
    ashkar::ui::setBtnVariant(scaleMBtn, "dark");
    ashkar::ui::setBtnVariant(scaleLBtn, "dark");
    scaleSBtn.onClick = [this] { applyScale(UiScale::Small); };
    scaleMBtn.onClick = [this] { applyScale(UiScale::Medium); };
    scaleLBtn.onClick = [this] { applyScale(UiScale::Large); };
    addAndMakeVisible(scaleSBtn);
    addAndMakeVisible(scaleMBtn);
    addAndMakeVisible(scaleLBtn);

    ashkar::ui::setBtnVariant(activeBypassBtn, "teal", false);
    activeBypassBtn.onClick = [this] {
        if (auto* param = processor.apvts.getParameter("bypass")) {
            const bool currentlyBypassed = *processor.apvts.getRawParameterValue("bypass") > 0.5f;
            param->setValueNotifyingHost(currentlyBypassed ? 0.0f : 1.0f);
        }
        syncButtonStatesFromParams();
    };
    addAndMakeVisible(activeBypassBtn);

    ashkar::ui::setBtnVariant(licenseInfoBtn, "dark");
    licenseInfoBtn.onClick = [this] {
        juce::Component::SafePointer<AshkarSubGlueEditor> safeEd(this);
        licenseStatusOverlay = std::make_unique<ashkar::ui::LicenseStatusComponent>(
            processor.getLicenseManager(), [safeEd] {
                juce::MessageManager::callAsync([safeEd] {
                    if (safeEd) {
                        safeEd->licenseStatusOverlay.reset();
                        safeEd->repaint();
                    }
                });
            });
        addAndMakeVisible(*licenseStatusOverlay);
        licenseStatusOverlay->setBounds(getLocalBounds());
        if (activationOverlay) activationOverlay->toFront(false);
    };
    addAndMakeVisible(licenseInfoBtn);

    // Transport & Gain Strip
    ashkar::ui::setBtnVariant(routeStatusBtn, "sand");
    routeStatusBtn.onClick = [this] {
        if (auto* param = processor.apvts.getParameter("det_source")) {
            const bool currentlyExt = *processor.apvts.getRawParameterValue("det_source") > 0.5f;
            param->setValueNotifyingHost(currentlyExt ? 0.0f : 1.0f);
        }
        syncButtonStatesFromParams();
    };
    addAndMakeVisible(routeStatusBtn);

    ashkar::ui::setBtnVariant(monoOutBtn, "red", true);
    monoOutAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, "mono_output", monoOutBtn);
    addAndMakeVisible(monoOutBtn);

    ashkar::ui::setBtnVariant(autoAnalyzeBtn, "teal");
    autoAnalyzeBtn.setToggleState(true, juce::dontSendNotification);
    autoAnalyzeBtn.onClick = [this] {
        const auto res = processor.runAutoAnalysisAndApply();
        showReportBar = true;
        if (!res.valid) {
            analysisWarning = true;
            analysisMessage = "No active Kick & Bass signal detected — play audio in your DAW first, then click AUTO ANALYZE.";
        } else {
            analysisWarning = false;
            analysisMessage =
                "KICK: " + juce::String(static_cast<int>(std::round(res.kickFundamentalHz))) + " Hz   ·   " +
                "BASS: " + juce::String(static_cast<int>(std::round(res.bassFundamentalHz))) + " Hz   ·   " +
                "CONFLICT: " + juce::String(static_cast<int>(std::round(res.conflictHz))) + " Hz (" +
                juce::String(static_cast<int>(std::round(res.overlapSeverity * 100.0f))) + "%)   ·   " +
                "REC: Duck " + juce::String(static_cast<int>(std::round(res.recommendedDuckAmount))) + "% (" +
                juce::String(res.recommendedAttackMs, 1) + "/" +
                juce::String(static_cast<int>(std::round(res.recommendedHoldMs))) + "/" +
                juce::String(static_cast<int>(std::round(res.recommendedReleaseMs))) + "ms) · Corr " +
                (res.phaseCorrelation >= 0.0f ? "+" : "") + juce::String(res.phaseCorrelation, 2);
        }
        syncButtonStatesFromParams();
        resized();
        repaint();
    };
    addAndMakeVisible(autoAnalyzeBtn);

    ashkar::ui::setBtnVariant(resetBtn, "square");
    resetBtn.onClick = [this] {
        processor.resetToFactoryDefault();
        autoAlignStatusText = "AUTO READY";
        showReportBar = false;
        syncButtonStatesFromParams();
        resized();
        repaint();
    };
    addAndMakeVisible(resetBtn);

    kickBusKnob = makeKnob("kick_level", "Kick Bus", "crimson", "dB", 1, 0.0f, true);
    bassBusKnob = makeKnob("bass_level", "Bass Bus", "amber", "dB", 1, 0.0f, true);
    inputGainKnob = makeKnob("input_gain", "Input", "teal", "dB", 1, 0.0f, true);
    outputGainKnob = makeKnob("output_gain", "Output", "teal", "dB", 1, 0.0f, true);

    ashkar::ui::setBtnVariant(closeReportBtn, "square");
    closeReportBtn.onClick = [this] {
        showReportBar = false;
        resized();
        repaint();
    };
    addChildComponent(closeReportBtn);

    // Central CRT + Metering
    crtPanel = std::make_unique<ashkar::ui::CrtAnalyzerPanel>(processor);
    addAndMakeVisible(*crtPanel);

    // 5 Module Cards
    modA = std::make_unique<ashkar::ui::ModuleCard>("A. Kick Detection & SC Trigger Filter",
                                                    "Transient-aware detection & isolated trigger bandpass",
                                                    ashkar::ui::ModuleCard::HeaderTheme::Teal,
                                                    processor.apvts, "det_enabled");
    modB = std::make_unique<ashkar::ui::ModuleCard>("B. Smart Sidechain Ducking",
                                                    "Click-free adaptive bass ducking with curve shaping",
                                                    ashkar::ui::ModuleCard::HeaderTheme::Amber,
                                                    processor.apvts, "duck_enabled");
    modC = std::make_unique<ashkar::ui::ModuleCard>("C. Dynamic Freq Ducking",
                                                    "Carves conflict band while preserving harmonics",
                                                    ashkar::ui::ModuleCard::HeaderTheme::Teal,
                                                    processor.apvts, "dyneq_enabled");
    modD = std::make_unique<ashkar::ui::ModuleCard>("D. Auto Phase & Alignment",
                                                    "Cross-correlation micro-delay & polarity control",
                                                    ashkar::ui::ModuleCard::HeaderTheme::Coral,
                                                    processor.apvts, "phase_enabled");
    modE = std::make_unique<ashkar::ui::ModuleCard>("E. Bass Glue & Enhancement",
                                                    "Saturation, harmonic sheen, sub weight & dry/wet mix",
                                                    ashkar::ui::ModuleCard::HeaderTheme::Split,
                                                    processor.apvts, "glue_enabled");
    addAndMakeVisible(*modA);
    addAndMakeVisible(*modB);
    addAndMakeVisible(*modC);
    addAndMakeVisible(*modD);
    addAndMakeVisible(*modE);

    // Module A Controls
    ashkar::ui::setBtnVariant(detInternalBtn, "teal");
    ashkar::ui::setBtnVariant(detExtScBtn, "teal");
    ashkar::ui::setBtnVariant(detAutoBtn, "teal");
    ashkar::ui::setBtnVariant(detManualBtn, "teal");
    detInternalBtn.onClick = [this] {
        if (auto* param = processor.apvts.getParameter("det_source")) param->setValueNotifyingHost(0.0f);
        syncButtonStatesFromParams();
    };
    detExtScBtn.onClick = [this] {
        if (auto* param = processor.apvts.getParameter("det_source")) param->setValueNotifyingHost(1.0f);
        syncButtonStatesFromParams();
    };
    detAutoBtn.onClick = [this] {
        processor.switchMode(true);
        syncButtonStatesFromParams();
    };
    detManualBtn.onClick = [this] {
        processor.switchMode(false);
        syncButtonStatesFromParams();
    };
    addAndMakeVisible(detInternalBtn);
    addAndMakeVisible(detExtScBtn);
    addAndMakeVisible(detAutoBtn);
    addAndMakeVisible(detManualBtn);

    sensKnob = makeKnob("sensitivity", "Sens", "teal", "%", 0, 62.0f, true);
    threshKnob = makeKnob("threshold_db", "Thresh", "teal", "dB", 1, -20.0f, true);
    scHpfKnob = makeKnob("sc_hpf", "SC HPF", "sand", "Hz", 0, 35.0f, true);
    scLpfKnob = makeKnob("sc_lpf", "SC LPF", "sand", "Hz", 0, 240.0f, true);
    scHpfKnob->onValueModified = [this](float val) {
        const float lpf = *processor.apvts.getRawParameterValue("sc_lpf");
        if (val > lpf - 30.0f) scHpfKnob->slider.setValue(lpf - 30.0f, juce::sendNotificationSync);
    };
    scLpfKnob->onValueModified = [this](float val) {
        const float hpf = *processor.apvts.getRawParameterValue("sc_hpf");
        if (val < hpf + 30.0f) scLpfKnob->slider.setValue(hpf + 30.0f, juce::sendNotificationSync);
    };

    ashkar::ui::setBtnVariant(scSoloBtn, "red", true);
    scSoloAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, "sc_solo", scSoloBtn);
    addAndMakeVisible(scSoloBtn);

    // Module B Controls
    ashkar::ui::setBtnVariant(duckNaturalBtn, "sand");
    ashkar::ui::setBtnVariant(duckAggrBtn, "red");
    duckNaturalBtn.onClick = [this] {
        if (auto* param = processor.apvts.getParameter("duck_mode")) param->setValueNotifyingHost(0.0f);
        syncButtonStatesFromParams();
    };
    duckAggrBtn.onClick = [this] {
        if (auto* param = processor.apvts.getParameter("duck_mode")) param->setValueNotifyingHost(1.0f);
        syncButtonStatesFromParams();
    };
    addAndMakeVisible(duckNaturalBtn);
    addAndMakeVisible(duckAggrBtn);

    auto bindCurveBtn = [this](juce::TextButton& btn, int idx) {
        ashkar::ui::setBtnVariant(btn, "curve");
        btn.onClick = [this, idx] {
            if (auto* param = processor.apvts.getParameter("duck_curve"))
                param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(idx)));
            syncButtonStatesFromParams();
        };
        addAndMakeVisible(btn);
    };
    bindCurveBtn(curveLinBtn, 0);
    bindCurveBtn(curveLogBtn, 1);
    bindCurveBtn(curveExpBtn, 2);
    bindCurveBtn(curveSBtn, 3);

    duckAmtKnob = makeKnob("duck_amount", "Amount", "teal", "%", 0, 45.0f, true);
    duckAtkKnob = makeKnob("duck_attack", "Attack", "crimson", "ms", 1, 4.0f, true);
    duckHoldKnob = makeKnob("duck_hold", "Hold", "amber", "ms", 0, 14.0f, true);
    duckRelKnob = makeKnob("duck_release", "Release", "amber", "ms", 0, 115.0f, true);
    addAndMakeVisible(duckCurveBox);

    // Module C Controls
    dynFocusKnob = makeKnob("dyn_focus", "Focus Freq", "crimson", "Hz", 0, 62.0f, false);
    dynDepthKnob = makeKnob("dyn_depth", "Depth", "amber", "dB", 1, 8.5f, false);
    dynQKnob = makeKnob("dyn_q", "Bandwidth Q", "crimson", "", 1, 1.6f, false);
    dynXoverKnob = makeKnob("dyn_xover", "Harmonic Split", "sand", "Hz", 0, 185.0f, false);

    // Module D Controls
    ashkar::ui::setBtnVariant(autoAlignBtn, "coral");
    autoAlignBtn.setToggleState(true, juce::dontSendNotification);
    autoAlignBtn.onClick = [this] {
        const auto res = processor.triggerAutoPhaseAlign();
        if (!res.valid) {
            autoAlignStatusText = "PLAY AUDIO TO ALIGN";
        } else {
            autoAlignStatusText = "ALIGNED " + juce::String(res.delayMs, 2) + "ms" +
                                  (res.invert ? " · INV" : "") + " (+" +
                                  juce::String(res.correlation, 2) + ")";
        }
        syncButtonStatesFromParams();
        repaint();
    };
    addAndMakeVisible(autoAlignBtn);

    ashkar::ui::setBtnVariant(phaseAutoLockBtn, "sand", true);
    phaseAutoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, "phase_auto", phaseAutoLockBtn);
    addAndMakeVisible(phaseAutoLockBtn);

    ashkar::ui::setBtnVariant(phaseInvertBtn, "red", true);
    phaseInvAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, "phase_invert", phaseInvertBtn);
    addAndMakeVisible(phaseInvertBtn);

    ashkar::ui::setBtnVariant(monoSubBtn, "teal", true);
    monoSubAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, "mono_sub", monoSubBtn);
    addAndMakeVisible(monoSubBtn);

    phaseDelayKnob = makeKnob("phase_delay_ms", "Micro-Delay", "crimson", "ms", 2, 0.0f, false);
    phaseDelayKnob->onValueModified = [this](float) {
        if (phaseDelayKnob->slider.isMouseButtonDown()) {
            if (auto* param = processor.apvts.getParameter("phase_auto"))
                param->setValueNotifyingHost(0.0f);
            autoAlignStatusText = "MANUAL OVERRIDE";
        }
    };

    // Module E Controls
    satDriveKnob = makeKnob("sat_drive", "Saturation", "teal", "%", 0, 24.0f, true);
    harmonicsKnob = makeKnob("harmonics", "Harmonics", "crimson", "%", 0, 32.0f, true);
    lowWeightKnob = makeKnob("low_weight", "Low Weight", "teal", "dB", 1, 1.5f, true);
    transientKnob = makeKnob("transient_pres", "Transient", "teal", "%", 0, 48.0f, true);
    glueCompKnob = makeKnob("glue_comp", "Glue Comp", "amber", "%", 0, 36.0f, true);
    glueMixKnob = makeKnob("glue_mix", "Dry / Wet", "crimson", "%", 0, 72.0f, true);

    setResizable(true, true);
    setResizeLimits(760, 595, 1480, 1020);
    setSize(980, 715);

    syncButtonStatesFromParams();
    syncActivationOverlay();
    startTimerHz(30);
}

AshkarSubGlueEditor::~AshkarSubGlueEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
    removeAllChildren();
    presetBrowserOverlay.reset();
    licenseStatusOverlay.reset();
    activationOverlay.reset();
}

void AshkarSubGlueEditor::parentHierarchyChanged() {
#ifdef _WIN32
    if (auto* peer = getPeer()) {
        const auto engines = peer->getAvailableRenderingEngines();
        for (int i = 0; i < engines.size(); ++i) {
            if (engines[i].containsIgnoreCase("Software")) {
                if (peer->getCurrentRenderingEngine() != i) {
                    peer->setCurrentRenderingEngine(i);
                    repaint();
                }
                break;
            }
        }
    }
#endif
}

void AshkarSubGlueEditor::applyScale(UiScale scale) {
    currentScale = scale;
    if (scale == UiScale::Small)       setSize(780, 620);
    else if (scale == UiScale::Medium) setSize(980, 715);
    else                               setSize(1180, 815);
    syncButtonStatesFromParams();
}

void AshkarSubGlueEditor::stepPreset(int delta) {
    const auto& specs = processor.getPresetManager().getFactorySpecs();
    if (specs.empty()) return;
    int idx = 0;
    const auto cur = processor.getActivePresetId();
    for (int i = 0; i < static_cast<int>(specs.size()); ++i) {
        if (cur == specs[static_cast<size_t>(i)].id) { idx = i; break; }
    }
    const int n = static_cast<int>(specs.size());
    const int nextIdx = (idx + delta + n) % n;
    processor.loadFactoryPreset(specs[static_cast<size_t>(nextIdx)].id);
    syncButtonStatesFromParams();
    repaint();
}

void AshkarSubGlueEditor::openPresetBrowser() {
    juce::Component::SafePointer<AshkarSubGlueEditor> safeEd(this);
    presetBrowserOverlay = std::make_unique<ashkar::ui::PresetBrowserOverlay>(
        processor,
        [safeEd] {
            if (safeEd) {
                safeEd->syncButtonStatesFromParams();
                safeEd->repaint();
            }
        },
        [safeEd] {
            juce::MessageManager::callAsync([safeEd] {
                if (safeEd) {
                    safeEd->presetBrowserOverlay.reset();
                    safeEd->repaint();
                }
            });
        });
    addAndMakeVisible(*presetBrowserOverlay);
    presetBrowserOverlay->setBounds(getLocalBounds());
    if (activationOverlay) activationOverlay->toFront(false);
}

void AshkarSubGlueEditor::syncActivationOverlay() {
    if (!processor.getLicenseManager().isLicensed()) {
        if (!activationOverlay) {
            juce::Component::SafePointer<AshkarSubGlueEditor> safeEd(this);
            activationOverlay = std::make_unique<ashkar::ui::ActivationComponent>(
                processor.getLicenseManager(), [safeEd] {
                    juce::MessageManager::callAsync([safeEd] {
                        if (safeEd) {
                            safeEd->activationOverlay.reset();
                            safeEd->repaint();
                        }
                    });
                });
            addAndMakeVisible(*activationOverlay);
            activationOverlay->setBounds(getLocalBounds());
            activationOverlay->toFront(false);
        }
    } else {
        activationOverlay.reset();
    }
}

void AshkarSubGlueEditor::syncButtonStatesFromParams() {
    const bool isAuto = processor.isCurrentAutoMode();
    const juce::String modeTxt = isAuto ? "MODE: AUTO" : "MODE: MANUAL";
    if (modeToggleBtn.getButtonText() != modeTxt)
        modeToggleBtn.setButtonText(modeTxt);
    if (modeToggleBtn.getToggleState() != isAuto)
        modeToggleBtn.setToggleState(isAuto, juce::dontSendNotification);

    const juce::String presetTxt = processor.getActivePresetName() + " / " + processor.getActivePresetCategory();
    if (presetCenterBtn.getButtonText() != presetTxt)
        presetCenterBtn.setButtonText(presetTxt);

    if (scaleSBtn.getToggleState() != (currentScale == UiScale::Small))
        scaleSBtn.setToggleState(currentScale == UiScale::Small, juce::dontSendNotification);
    if (scaleMBtn.getToggleState() != (currentScale == UiScale::Medium))
        scaleMBtn.setToggleState(currentScale == UiScale::Medium, juce::dontSendNotification);
    if (scaleLBtn.getToggleState() != (currentScale == UiScale::Large))
        scaleLBtn.setToggleState(currentScale == UiScale::Large, juce::dontSendNotification);

    const bool bypassed = *processor.apvts.getRawParameterValue("bypass") > 0.5f;
    const juce::String bypassTxt = bypassed ? "BYPASSED" : "ACTIVE";
    const juce::String wantVariant = bypassed ? "dark" : "teal";
    if (activeBypassBtn.getButtonText() != bypassTxt) {
        activeBypassBtn.setButtonText(bypassTxt);
        ashkar::ui::setBtnVariant(activeBypassBtn, wantVariant, false);
        activeBypassBtn.setToggleState(!bypassed, juce::dontSendNotification);
        activeBypassBtn.repaint();
    }

    const bool extSc = *processor.apvts.getRawParameterValue("det_source") > 0.5f;
    routeStatusBtn.setButtonText(extSc ? "SRC: EXT SIDECHAIN" : "SRC: INTERNAL BUS");
    routeStatusBtn.setToggleState(extSc, juce::dontSendNotification);

    detInternalBtn.setToggleState(!extSc, juce::dontSendNotification);
    detExtScBtn.setToggleState(extSc, juce::dontSendNotification);
    detAutoBtn.setToggleState(isAuto, juce::dontSendNotification);
    detManualBtn.setToggleState(!isAuto, juce::dontSendNotification);
    threshKnob->setEnabledState(!isAuto && (*processor.apvts.getRawParameterValue("det_enabled") > 0.5f));

    const bool scSolo = *processor.apvts.getRawParameterValue("sc_solo") > 0.5f;
    scSoloBtn.setButtonText(scSolo ? "LISTENING SC BAND" : "LISTEN / SOLO SC");

    const bool aggr = *processor.apvts.getRawParameterValue("duck_mode") > 0.5f;
    duckNaturalBtn.setToggleState(!aggr, juce::dontSendNotification);
    duckAggrBtn.setToggleState(aggr, juce::dontSendNotification);

    const int curveIdx = static_cast<int>(*processor.apvts.getRawParameterValue("duck_curve"));
    curveLinBtn.setToggleState(curveIdx == 0, juce::dontSendNotification);
    curveLogBtn.setToggleState(curveIdx == 1, juce::dontSendNotification);
    curveExpBtn.setToggleState(curveIdx == 2, juce::dontSendNotification);
    curveSBtn.setToggleState(curveIdx == 3, juce::dontSendNotification);

    const bool pAuto = *processor.apvts.getRawParameterValue("phase_auto") > 0.5f;
    phaseAutoLockBtn.setButtonText(pAuto ? "AUTO LOCK" : "MANUAL");
    if (!pAuto && autoAlignStatusText == "AUTO READY") autoAlignStatusText = "MANUAL OVERRIDE";
    else if (pAuto && autoAlignStatusText == "MANUAL OVERRIDE") autoAlignStatusText = "AUTO READY";

    const bool detEn = *processor.apvts.getRawParameterValue("det_enabled") > 0.5f;
    const bool duckEn = *processor.apvts.getRawParameterValue("duck_enabled") > 0.5f;
    const bool dynEn = *processor.apvts.getRawParameterValue("dyneq_enabled") > 0.5f;
    const bool phaseEn = *processor.apvts.getRawParameterValue("phase_enabled") > 0.5f;
    const bool glueEn = *processor.apvts.getRawParameterValue("glue_enabled") > 0.5f;

    modA->setModuleActive(detEn);
    modB->setModuleActive(duckEn);
    modC->setModuleActive(dynEn);
    modD->setModuleActive(phaseEn);
    modE->setModuleActive(glueEn);

    detInternalBtn.setEnabled(detEn); detExtScBtn.setEnabled(detEn);
    detAutoBtn.setEnabled(detEn); detManualBtn.setEnabled(detEn);
    sensKnob->setEnabledState(detEn);
    scHpfKnob->setEnabledState(detEn); scLpfKnob->setEnabledState(detEn);
    scSoloBtn.setEnabled(detEn);

    duckNaturalBtn.setEnabled(duckEn); duckAggrBtn.setEnabled(duckEn);
    curveLinBtn.setEnabled(duckEn); curveLogBtn.setEnabled(duckEn);
    curveExpBtn.setEnabled(duckEn); curveSBtn.setEnabled(duckEn);
    duckAmtKnob->setEnabledState(duckEn); duckAtkKnob->setEnabledState(duckEn);
    duckHoldKnob->setEnabledState(duckEn); duckRelKnob->setEnabledState(duckEn);

    dynFocusKnob->setEnabledState(dynEn); dynDepthKnob->setEnabledState(dynEn);
    dynQKnob->setEnabledState(dynEn); dynXoverKnob->setEnabledState(dynEn);

    autoAlignBtn.setEnabled(phaseEn); phaseAutoLockBtn.setEnabled(phaseEn);
    phaseInvertBtn.setEnabled(phaseEn); monoSubBtn.setEnabled(phaseEn);
    phaseDelayKnob->setEnabledState(phaseEn);

    satDriveKnob->setEnabledState(glueEn); harmonicsKnob->setEnabledState(glueEn);
    lowWeightKnob->setEnabledState(glueEn); transientKnob->setEnabledState(glueEn);
    glueCompKnob->setEnabledState(glueEn); glueMixKnob->setEnabledState(glueEn);
}

void AshkarSubGlueEditor::timerCallback() {
    if (crtPanel) crtPanel->tickTelemetry();

    const bool playing = processor.atomicSignalPlaying.load(std::memory_order_relaxed);
    const bool duckOn = *processor.apvts.getRawParameterValue("duck_enabled") > 0.5f;
    const bool bypassed = *processor.apvts.getRawParameterValue("bypass") > 0.5f;
    duckCurveBox.updateState(
        *processor.apvts.getRawParameterValue("duck_amount"),
        *processor.apvts.getRawParameterValue("duck_attack"),
        *processor.apvts.getRawParameterValue("duck_hold"),
        *processor.apvts.getRawParameterValue("duck_release"),
        static_cast<int>(*processor.apvts.getRawParameterValue("duck_curve")),
        *processor.apvts.getRawParameterValue("duck_mode") > 0.5f,
        processor.atomicDuckEnvelope.load(std::memory_order_relaxed),
        playing && duckOn && !bypassed);

    syncButtonStatesFromParams();
    repaint(trigBandRect);
    repaint(phaseStatusRect);
}

void AshkarSubGlueEditor::paint(juce::Graphics& g) {
    const auto full = getLocalBounds().toFloat();
    if (full.isEmpty()) return;

    // Warm Vintage Parchment Backdrop + Subtle Grid Texture
    juce::ColourGradient bgGrad(juce::Colour(0xFFFDFBF4), full.getTopLeft(),
                                juce::Colour(0xFFE7D7B7), full.getBottomRight(), false);
    bgGrad.addColour(0.55, juce::Colour(0xFFF4E9D2));
    g.setGradientFill(bgGrad);
    g.fillRect(full);

    g.setColour(juce::Colour(0x0C5D412C));
    for (int y = headerRect.getBottom(); y < getHeight(); y += 18) {
        g.drawHorizontalLine(y, 0.0f, static_cast<float>(getWidth()));
    }

    // Top Coral Glass Header Ribbon
    const auto hr = headerRect.toFloat();
    if (!hr.isEmpty()) {
        juce::ColourGradient headGrad(juce::Colour(0xFFD76D5B), hr.getTopLeft(),
                                      juce::Colour(0xFFC85C4B), hr.getBottomLeft(), false);
        g.setGradientFill(headGrad);
        g.fillRect(hr);
        g.setColour(juce::Colour(0x70FFF4EB));
        g.drawHorizontalLine(static_cast<int>(hr.getY()), hr.getX(), hr.getRight());
        g.setColour(juce::Colour(0x552D1D12));
        g.drawHorizontalLine(static_cast<int>(hr.getBottom()) - 1, hr.getX(), hr.getRight());
    }

    // Brand Teal Pill
    const auto bp = brandPillRect.toFloat();
    if (!bp.isEmpty()) {
        juce::ColourGradient brandGrad(juce::Colour(0xFF77A69E), bp.getTopLeft(),
                                       juce::Colour(0xFF5B8A82), bp.getBottomLeft(), false);
        g.setGradientFill(brandGrad);
        g.fillRoundedRectangle(bp, bp.getHeight() * 0.5f);
        g.setColour(juce::Colour(0x88FFFFFF));
        g.drawRoundedRectangle(bp, bp.getHeight() * 0.5f, 1.1f);
        g.setColour(juce::Colour(0xFFFAF3E3));
        g.setFont(ashkar::ui::AshkarLookAndFeel::makeDisplayFont(bp.getHeight() * 0.50f, true));
        g.drawText("ASHKAR SUB-GLUE", bp, juce::Justification::centred);
    }

    // Center Dark Smoked-Glass Preset Browser Pill
    const auto pp = presetPillRect.toFloat();
    if (!pp.isEmpty()) {
        g.setColour(juce::Colour(0xCC3B281C));
        g.fillRoundedRectangle(pp, pp.getHeight() * 0.5f);
        g.setColour(juce::Colour(0x45FFFFFF));
        g.drawRoundedRectangle(pp, pp.getHeight() * 0.5f, 1.0f);
    }

    // Scale Group Smoked-Glass Container
    const auto sg = scaleGroupRect.toFloat();
    if (!sg.isEmpty()) {
        g.setColour(juce::Colour(0xCC3B281C));
        g.fillRoundedRectangle(sg, sg.getHeight() * 0.5f);
        g.setColour(juce::Colour(0x40FFFFFF));
        g.drawRoundedRectangle(sg, sg.getHeight() * 0.5f, 1.0f);
    }

    // Transport & Gain Strip + 4 Corner Screws
    const auto sr = stripRect.toFloat();
    if (!sr.isEmpty()) {
        ashkar::ui::AshkarLookAndFeel::drawPanelSurface(g, sr, 11.0f);
        ashkar::ui::AshkarLookAndFeel::drawCornerScrew(g, sr.getX() + 7.5f, sr.getY() + 7.5f, 3.2f);
        ashkar::ui::AshkarLookAndFeel::drawCornerScrew(g, sr.getRight() - 7.5f, sr.getY() + 7.5f, 3.2f);
        ashkar::ui::AshkarLookAndFeel::drawCornerScrew(g, sr.getX() + 7.5f, sr.getBottom() - 7.5f, 3.2f);
        ashkar::ui::AshkarLookAndFeel::drawCornerScrew(g, sr.getRight() - 7.5f, sr.getBottom() - 7.5f, 3.2f);
    }

    // Auto Analysis Report Strip (if open)
    if (showReportBar && !reportRect.isEmpty()) {
        const auto rr = reportRect.toFloat();
        g.setColour(analysisWarning ? juce::Colour(0xD8F8E2DA) : juce::Colour(0xE8FBF4E5));
        g.fillRoundedRectangle(rr, 9.0f);
        g.setColour(analysisWarning ? juce::Colour(0xB3C85C4B) : juce::Colour(0x555D412C));
        g.drawRoundedRectangle(rr, 9.0f, 1.0f);
        g.setColour(analysisWarning ? juce::Colour(0xFF7A291C) : juce::Colour(0xFF24150B));
        g.setFont(ashkar::ui::AshkarLookAndFeel::makeMonoFont(9.5f, analysisWarning));
        g.drawFittedText(analysisMessage, reportRect.reduced(10, 2).withTrimmedRight(28),
                         juce::Justification::centredLeft, 1);
    }

    // Module A Trigger Band Readout
    if (!trigBandRect.isEmpty()) {
        g.setColour(juce::Colour(0x336A4C36));
        g.drawHorizontalLine(trigBandRect.getY(), static_cast<float>(trigBandRect.getX()),
                             static_cast<float>(trigBandRect.getRight()));
        const int hpf = static_cast<int>(std::round(*processor.apvts.getRawParameterValue("sc_hpf")));
        const int lpf = static_cast<int>(std::round(*processor.apvts.getRawParameterValue("sc_lpf")));
        g.setColour(juce::Colour(0xFF4A3321));
        g.setFont(ashkar::ui::AshkarLookAndFeel::makeMonoFont(9.3f, true));
        g.drawText("TRIGGER BAND: " + juce::String(hpf) + " Hz - " + juce::String(lpf) + " Hz",
                   trigBandRect.withTrimmedRight(130), juce::Justification::centredLeft);
    }

    // Module D Status Text
    if (!phaseStatusRect.isEmpty()) {
        g.setColour(juce::Colour(0xFF5E4431));
        g.setFont(ashkar::ui::AshkarLookAndFeel::makeMonoFont(8.8f, true));
        g.drawFittedText(autoAlignStatusText, phaseStatusRect, juce::Justification::centred, 2);
    }
}

void AshkarSubGlueEditor::resized() {
    if (!crtPanel || !modA || !modB || !modC || !modD || !modE ||
        !kickBusKnob || !bassBusKnob || !inputGainKnob || !outputGainKnob ||
        !sensKnob || !threshKnob || !scHpfKnob || !scLpfKnob ||
        !duckAmtKnob || !duckAtkKnob || !duckHoldKnob || !duckRelKnob ||
        !dynFocusKnob || !dynDepthKnob || !dynQKnob || !dynXoverKnob ||
        !phaseDelayKnob || !satDriveKnob || !harmonicsKnob || !lowWeightKnob ||
        !transientKnob || !glueCompKnob || !glueMixKnob)
        return;

    const int W = getWidth();
    if (W <= 0 || getHeight() <= 0) return;
    const float sc = juce::jlimit(0.75f, 1.35f, static_cast<float>(W) / 980.0f);
    const int pad = juce::roundToInt(10.0f * sc);
    const int gap = juce::roundToInt(8.0f * sc);

    // 1. Header Ribbon
    const int headerH = juce::roundToInt(40.0f * sc);
    headerRect = { 0, 0, W, headerH };
    auto hr = headerRect.reduced(pad, juce::roundToInt(6.0f * sc));

    brandPillRect = hr.removeFromLeft(juce::roundToInt(142.0f * sc));
    hr.removeFromLeft(gap);
    modeToggleBtn.setBounds(hr.removeFromLeft(juce::roundToInt(96.0f * sc)));
    hr.removeFromLeft(gap);

    licenseInfoBtn.setBounds(hr.removeFromRight(juce::roundToInt(66.0f * sc)));
    hr.removeFromRight(juce::roundToInt(6.0f * sc));
    activeBypassBtn.setBounds(hr.removeFromRight(juce::roundToInt(76.0f * sc)));
    hr.removeFromRight(juce::roundToInt(6.0f * sc));

    scaleGroupRect = hr.removeFromRight(juce::roundToInt(76.0f * sc));
    auto sg = scaleGroupRect.reduced(3, 2);
    const int sw = sg.getWidth() / 3;
    scaleSBtn.setBounds(sg.removeFromLeft(sw));
    scaleMBtn.setBounds(sg.removeFromLeft(sw));
    scaleLBtn.setBounds(sg);
    hr.removeFromRight(gap);

    presetPillRect = hr;
    auto pp = presetPillRect.reduced(4, 1);
    prevPresetBtn.setBounds(pp.removeFromLeft(22));
    nextPresetBtn.setBounds(pp.removeFromRight(22));
    presetCenterBtn.setBounds(pp);

    // 2. Main Interior
    auto body = getLocalBounds().withTrimmedTop(headerH).reduced(pad, juce::roundToInt(8.0f * sc));

    // Transport & Gain Strip
    const int stripH = juce::roundToInt(70.0f * sc);
    stripRect = body.removeFromTop(stripH);
    auto st = stripRect.reduced(juce::roundToInt(14.0f * sc), juce::roundToInt(5.0f * sc));

    // Right: 4 Small Knobs + Reset Button
    const int knobW = juce::roundToInt(56.0f * sc);
    auto rightStrip = st.removeFromRight(knobW * 4 + juce::roundToInt(58.0f * sc));
    resetBtn.setBounds(rightStrip.removeFromRight(juce::roundToInt(50.0f * sc)).withSizeKeepingCentre(juce::roundToInt(46.0f * sc), juce::roundToInt(24.0f * sc)));
    rightStrip.removeFromRight(4);
    outputGainKnob->setBounds(rightStrip.removeFromRight(knobW));
    inputGainKnob->setBounds(rightStrip.removeFromRight(knobW));
    bassBusKnob->setBounds(rightStrip.removeFromRight(knobW));
    kickBusKnob->setBounds(rightStrip.removeFromRight(knobW));

    // Left: Source Pill + Mono Out + Auto Analyze
    const int btnH = juce::roundToInt(25.0f * sc);
    auto leftStrip = st.withHeight(btnH).withCentre({ st.getX() + st.getWidth() / 2, st.getCentreY() });
    routeStatusBtn.setBounds(leftStrip.removeFromLeft(juce::roundToInt(132.0f * sc)));
    leftStrip.removeFromLeft(6);
    monoOutBtn.setBounds(leftStrip.removeFromLeft(juce::roundToInt(82.0f * sc)));
    leftStrip.removeFromLeft(6);
    autoAnalyzeBtn.setBounds(leftStrip.removeFromLeft(juce::roundToInt(114.0f * sc)));

    body.removeFromTop(juce::roundToInt(6.0f * sc));

    // Optional Auto Analyze Report Strip
    if (showReportBar) {
        const int repH = juce::roundToInt(26.0f * sc);
        reportRect = body.removeFromTop(repH);
        closeReportBtn.setVisible(true);
        closeReportBtn.setBounds(reportRect.getRight() - 24, reportRect.getY() + 3, 20, repH - 6);
        body.removeFromTop(juce::roundToInt(6.0f * sc));
    } else {
        reportRect = {};
        closeReportBtn.setVisible(false);
    }

    // 3. Central CRT Analyzer + Fader Metering
    const int crtH = juce::jmax(0, juce::roundToInt(static_cast<float>(body.getHeight()) * 0.34f));
    crtPanel->setBounds(body.removeFromTop(crtH));
    body.removeFromTop(gap);

    // 4. Modules Row 1 (A & B) + Row 2 (C, D, E)
    const int row1H = juce::jmax(0, static_cast<int>(static_cast<float>(juce::jmax(0, body.getHeight() - gap)) * 0.51f));
    auto row1 = body.removeFromTop(row1H);
    body.removeFromTop(gap);
    auto row2 = body;

    const int halfW = juce::jmax(0, (row1.getWidth() - gap) / 2);
    modA->setBounds(row1.removeFromLeft(halfW));
    row1.removeFromLeft(gap);
    modB->setBounds(row1);

    const int thirdW = juce::jmax(0, (row2.getWidth() - gap * 2) / 3);
    modC->setBounds(row2.removeFromLeft(thirdW));
    row2.removeFromLeft(gap);
    modD->setBounds(row2.removeFromLeft(thirdW));
    row2.removeFromLeft(gap);
    modE->setBounds(row2);

    // Layout Controls inside Module A
    {
        auto aBody = modA->getBodyBounds().translated(modA->getX(), modA->getY());
        auto topPills = aBody.removeFromTop(juce::roundToInt(21.0f * sc));
        const int p1 = juce::roundToInt(66.0f * sc);
        const int p2 = juce::roundToInt(92.0f * sc);
        detInternalBtn.setBounds(topPills.removeFromLeft(p1));
        topPills.removeFromLeft(4);
        detExtScBtn.setBounds(topPills.removeFromLeft(p2));

        const int mW = juce::roundToInt(54.0f * sc);
        detManualBtn.setBounds(topPills.removeFromRight(mW));
        topPills.removeFromRight(4);
        detAutoBtn.setBounds(topPills.removeFromRight(juce::roundToInt(46.0f * sc)));

        trigBandRect = aBody.removeFromBottom(juce::roundToInt(24.0f * sc));
        scSoloBtn.setBounds(trigBandRect.getRight() - juce::roundToInt(122.0f * sc),
                            trigBandRect.getY() + 3, juce::roundToInt(122.0f * sc),
                            juce::jmax(1, trigBandRect.getHeight() - 4));

        auto knobs = aBody.reduced(0, 2);
        const int kw = juce::jmax(0, knobs.getWidth() / 4);
        sensKnob->setBounds(knobs.removeFromLeft(kw));
        threshKnob->setBounds(knobs.removeFromLeft(kw));
        scHpfKnob->setBounds(knobs.removeFromLeft(kw));
        scLpfKnob->setBounds(knobs);
    }

    // Layout Controls inside Module B
    {
        auto bBody = modB->getBodyBounds().translated(modB->getX(), modB->getY());
        auto topPills = bBody.removeFromTop(juce::roundToInt(21.0f * sc));
        duckNaturalBtn.setBounds(topPills.removeFromLeft(juce::roundToInt(64.0f * sc)));
        topPills.removeFromLeft(4);
        duckAggrBtn.setBounds(topPills.removeFromLeft(juce::roundToInt(76.0f * sc)));

        const int cw = juce::roundToInt(45.0f * sc);
        curveSBtn.setBounds(topPills.removeFromRight(cw + 8));
        topPills.removeFromRight(2);
        curveExpBtn.setBounds(topPills.removeFromRight(juce::jmax(20, cw - 8)));
        topPills.removeFromRight(2);
        curveLogBtn.setBounds(topPills.removeFromRight(juce::jmax(20, cw - 8)));
        topPills.removeFromRight(2);
        curveLinBtn.setBounds(topPills.removeFromRight(cw));

        duckCurveBox.setBounds(bBody.removeFromBottom(juce::roundToInt(29.0f * sc)));
        auto knobs = bBody.reduced(0, 2);
        const int kw = juce::jmax(0, knobs.getWidth() / 4);
        duckAmtKnob->setBounds(knobs.removeFromLeft(kw));
        duckAtkKnob->setBounds(knobs.removeFromLeft(kw));
        duckHoldKnob->setBounds(knobs.removeFromLeft(kw));
        duckRelKnob->setBounds(knobs);
    }

    // Layout Controls inside Module C (2x2)
    {
        auto cBody = modC->getBodyBounds().translated(modC->getX(), modC->getY());
        const int rowH = juce::jmax(0, cBody.getHeight() / 2);
        auto rTop = cBody.removeFromTop(rowH);
        const int kw = juce::jmax(0, rTop.getWidth() / 2);
        dynFocusKnob->setBounds(rTop.removeFromLeft(kw));
        dynDepthKnob->setBounds(rTop);
        dynQKnob->setBounds(cBody.removeFromLeft(kw));
        dynXoverKnob->setBounds(cBody);
    }

    // Layout Controls inside Module D
    {
        auto dBody = modD->getBodyBounds().translated(modD->getX(), modD->getY());
        auto topBar = dBody.removeFromTop(juce::roundToInt(24.0f * sc));
        phaseAutoLockBtn.setBounds(topBar.removeFromRight(juce::roundToInt(76.0f * sc)));
        topBar.removeFromRight(5);
        autoAlignBtn.setBounds(topBar);

        dBody.removeFromTop(4);
        auto leftK = dBody.removeFromLeft(juce::jmax(0, dBody.getWidth() / 2));
        phaseDelayKnob->setBounds(leftK.withSizeKeepingCentre(juce::jmin(leftK.getWidth(), juce::roundToInt(106.0f * sc)),
                                                              juce::jmin(leftK.getHeight(), juce::roundToInt(98.0f * sc))));

        auto rightCol = dBody.reduced(4, 4);
        const int bH = juce::roundToInt(22.0f * sc);
        phaseInvertBtn.setBounds(rightCol.removeFromTop(bH));
        rightCol.removeFromTop(5);
        monoSubBtn.setBounds(rightCol.removeFromTop(bH));
        rightCol.removeFromTop(4);
        phaseStatusRect = rightCol;
    }

    // Layout Controls inside Module E (3x2)
    {
        auto eBody = modE->getBodyBounds().translated(modE->getX(), modE->getY());
        const int rowH = juce::jmax(0, eBody.getHeight() / 2);
        auto rTop = eBody.removeFromTop(rowH);
        const int kw = juce::jmax(0, rTop.getWidth() / 3);
        satDriveKnob->setBounds(rTop.removeFromLeft(kw));
        harmonicsKnob->setBounds(rTop.removeFromLeft(kw));
        lowWeightKnob->setBounds(rTop);
        transientKnob->setBounds(eBody.removeFromLeft(kw));
        glueCompKnob->setBounds(eBody.removeFromLeft(kw));
        glueMixKnob->setBounds(eBody);
    }

    // Overlays
    if (presetBrowserOverlay) presetBrowserOverlay->setBounds(getLocalBounds());
    if (licenseStatusOverlay) licenseStatusOverlay->setBounds(getLocalBounds());
    if (activationOverlay) {
        activationOverlay->setBounds(getLocalBounds());
        activationOverlay->toFront(false);
    }
}
