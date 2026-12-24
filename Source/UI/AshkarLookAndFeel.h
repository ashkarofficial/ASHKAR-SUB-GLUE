#pragma once
#include <JuceHeader.h>
#include <cmath>

namespace ashkar::ui {

class AshkarLookAndFeel : public juce::LookAndFeel_V4 {
public:
    AshkarLookAndFeel() {
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xFFF6EEDB));
        setColour(juce::Label::textColourId, juce::Colour(0xFF2D1D12));
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, const float rotaryStartAngle,
                          const float rotaryEndAngle, juce::Slider&) override {
        const auto radius = static_cast<float>(juce::jmin(width, height)) * 0.36f;
        const auto cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
        const auto cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // 15 vintage radial calibration ticks
        for (int i = 0; i < 15; ++i) {
            const float t = static_cast<float>(i) / 14.0f;
            const float ta = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
            const float r0 = radius * 1.12f;
            const float r1 = radius * (i == 0 || i == 7 || i == 14 ? 1.32f : 1.24f);
            g.setColour(t <= sliderPos + 0.02f ? juce::Colour(0xFF3A2618) : juce::Colour(0xFF8B7058));
            g.drawLine(cx + std::sin(ta) * r0, cy - std::cos(ta) * r0,
                       cx + std::sin(ta) * r1, cy - std::cos(ta) * r1, 1.4f);
        }

        // Outer cream bevel collar
        g.setColour(juce::Colour(0xFFECE0C6));
        g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
        g.setColour(juce::Colour(0xFF3C281A));
        g.drawEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.5f);

        // Inner colored cap
        g.setColour(juce::Colour(0xFF609B93));
        g.fillEllipse(cx - radius * 0.78f, cy - radius * 0.78f, radius * 1.56f, radius * 1.56f);
        g.setColour(juce::Colour(0xFF3C281A));
        g.drawEllipse(cx - radius * 0.78f, cy - radius * 0.78f, radius * 1.56f, radius * 1.56f, 1.25f);

        // Dark espresso pointer needle
        juce::Path pointer;
        pointer.addRoundedRectangle(-1.2f, -radius * 0.72f, 2.4f, radius * 0.58f, 1.0f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
        g.setColour(juce::Colour(0xFF2D1D12));
        g.fillPath(pointer);
    }
};

} // namespace ashkar::ui
