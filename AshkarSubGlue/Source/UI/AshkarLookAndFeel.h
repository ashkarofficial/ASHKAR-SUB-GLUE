#pragma once
#include <JuceHeader.h>
#include <cmath>

namespace ashkar::ui {

class AshkarLookAndFeel : public juce::LookAndFeel_V4 {
public:
    AshkarLookAndFeel() {
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xFFF6EEDB));
        setColour(juce::Label::textColourId, juce::Colour(0xFF2D1D12));
        setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xFF24232D));
        setColour(juce::TextEditor::textColourId, juce::Colour(0xFFF2EAD3));
        setColour(juce::TextEditor::outlineColourId, juce::Colour(0x66F2D694));
        setColour(juce::TextEditor::focusedOutlineColourId, juce::Colour(0xFFE6B44C));
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xFF24232D));
        setColour(juce::ComboBox::textColourId, juce::Colour(0xFFF2EAD3));
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0x66F2D694));
        setColour(juce::ComboBox::arrowColourId, juce::Colour(0xFFE6B44C));
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xFF24232D));
        setColour(juce::PopupMenu::textColourId, juce::Colour(0xFFF2EAD3));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xFF5D968F));
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour(0xFFFAF3E3));
        setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xFF9F8163));
    }

    static juce::Font makeDisplayFont(float sizePx, bool bold = true) {
        const float safeH = juce::jmax(6.0f, sizePx);
        return juce::Font(juce::FontOptions(safeH, bold ? juce::Font::bold : juce::Font::plain));
    }

    static juce::Font makeMonoFont(float sizePx, bool bold = false) {
        const float safeH = juce::jmax(6.0f, sizePx);
        return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(),
                                             safeH, bold ? juce::Font::bold : juce::Font::plain));
    }

    static void drawPanelSurface(juce::Graphics& g, juce::Rectangle<float> bounds, float radius) {
        if (bounds.isEmpty() || bounds.getWidth() < 1.0f || bounds.getHeight() < 1.0f) return;
        juce::ColourGradient grad(juce::Colour(0xEEFDF9EE), bounds.getTopLeft(),
                                  juce::Colour(0xE8EFE0C2), bounds.getBottomRight(), false);
        grad.addColour(0.55, juce::Colour(0xEAF8EED8));
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, radius);

        g.setColour(juce::Colour(0x555D412C));
        g.drawRoundedRectangle(bounds.reduced(0.5f), radius, 1.0f);
        g.setColour(juce::Colour(0xBBFFFFFF));
        g.drawRoundedRectangle(bounds.reduced(1.5f), juce::jmax(1.0f, radius - 1.0f), 1.0f);
    }

    static void drawCornerScrew(juce::Graphics& g, float cx, float cy, float r) {
        g.setColour(juce::Colour(0x553C281A));
        g.fillEllipse(cx - r, cy - r + 0.8f, r * 2.0f, r * 2.0f);
        juce::ColourGradient sg(juce::Colour(0xFFD6C29D), cx - r, cy - r,
                                juce::Colour(0xFF967A5B), cx + r, cy + r, false);
        g.setGradientFill(sg);
        g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour(juce::Colour(0xAA4A3321));
        g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 0.9f);
        g.setColour(juce::Colour(0xCC3C281A));
        g.drawLine(cx - r * 0.52f, cy - r * 0.25f, cx + r * 0.52f, cy + r * 0.25f, 1.15f);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, const float rotaryStartAngle,
                          const float rotaryEndAngle, juce::Slider& slider) override {
        const auto area = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                 static_cast<float>(width), static_cast<float>(height));
        const float dim = juce::jmin(area.getWidth(), area.getHeight());
        if (dim < 6.0f) return;
        const float outerR = dim * 0.42f;
        const float collarR = outerR * 0.77f;
        const float capR = outerR * 0.59f;
        const float cx = area.getCentreX();
        const float cy = area.getCentreY();
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        const bool activeDrag = slider.isMouseOverOrDragging() && slider.isEnabled();

        // Accent palette lookup
        const auto accent = slider.getProperties().getWithDefault("accent", juce::String("amber")).toString();
        juce::Colour hiCol(0xFFF4CE74), midCol(0xFFE6B44C), shCol(0xFFBE8C2D);
        if (accent == "teal") {
            hiCol = juce::Colour(0xFF84BEB6); midCol = juce::Colour(0xFF609B93); shCol = juce::Colour(0xFF43736D);
        } else if (accent == "crimson") {
            hiCol = juce::Colour(0xFFF09B80); midCol = juce::Colour(0xFFDE785A); shCol = juce::Colour(0xFFB2553B);
        } else if (accent == "sand") {
            hiCol = juce::Colour(0xFFFAF3E3); midCol = juce::Colour(0xFFECE0C6); shCol = juce::Colour(0xFFC8B899);
        }

        // 15 vintage radial ticks
        constexpr int tickCount = 15;
        for (int i = 0; i < tickCount; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(tickCount - 1);
            const float ta = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
            const bool isMajor = (i == 0 || i == 7 || i == tickCount - 1);
            const float r0 = collarR + juce::jmax(1.6f, outerR * 0.08f);
            const float r1 = outerR + (isMajor ? 1.8f : 0.4f);
            g.setColour(t <= sliderPos + 0.02f ? juce::Colour(0xFF26170D) : juce::Colour(0xFF7D634C));
            g.drawLine(cx + std::sin(ta) * r0, cy - std::cos(ta) * r0,
                       cx + std::sin(ta) * r1, cy - std::cos(ta) * r1,
                       isMajor ? 1.55f : 1.05f);
        }

        // Ambient shadow
        g.setColour(juce::Colour(0x2E2D1D12));
        g.fillEllipse(cx - collarR - 0.5f, cy - collarR + 1.5f, (collarR + 0.5f) * 2.0f, (collarR + 0.5f) * 2.0f);

        // Frosted cream collar
        juce::ColourGradient collarGrad(juce::Colour(0xE8FFFFFF), cx, cy - collarR,
                                        juce::Colour(0x9CD8C6A8), cx, cy + collarR, false);
        collarGrad.addColour(0.55, juce::Colour(0xBBF8F0E0));
        g.setGradientFill(collarGrad);
        g.fillEllipse(cx - collarR, cy - collarR, collarR * 2.0f, collarR * 2.0f);
        g.setColour(activeDrag ? juce::Colour(0xFF2D1D12) : juce::Colour(0x994A3321));
        g.drawEllipse(cx - collarR, cy - collarR, collarR * 2.0f, collarR * 2.0f, activeDrag ? 1.5f : 1.0f);

        // Tinted glass cap
        juce::ColourGradient capGrad(hiCol.withAlpha(0.95f), cx - capR * 0.6f, cy - capR,
                                     shCol.withAlpha(0.96f), cx + capR * 0.6f, cy + capR, false);
        capGrad.addColour(0.52, midCol.withAlpha(0.88f));
        g.setGradientFill(capGrad);
        g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
        g.setColour(juce::Colour(0x8C2D1D12));
        g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 1.05f);

        // Top specular glass dome glare
        juce::ColourGradient glareGrad(juce::Colour(0x8CFFFFFF), cx, cy - capR * 0.72f,
                                       juce::Colour(0x00FFFFFF), cx, cy, false);
        g.setGradientFill(glareGrad);
        g.fillEllipse(cx - capR * 0.66f, cy - capR * 0.68f, capR * 1.32f, capR * 0.68f);

        // Inner rim highlight
        g.setColour(juce::Colour(0x85FFFFFF));
        g.drawEllipse(cx - capR + 1.0f, cy - capR + 1.0f, (capR - 1.0f) * 2.0f, (capR - 1.0f) * 2.0f, 0.8f);

        // Center dot + crisp espresso pointer
        g.setColour(juce::Colour(0xFF3C281A));
        g.fillEllipse(cx - 1.7f, cy - 1.7f, 3.4f, 3.4f);

        const float ptrStart = juce::jmax(2.0f, capR * 0.2f);
        const float ptrEnd = capR - 2.0f;
        g.setColour(juce::Colour(0xFF2D1D12));
        g.drawLine(cx + std::sin(angle) * ptrStart, cy - std::cos(angle) * ptrStart,
                   cx + std::sin(angle) * ptrEnd, cy - std::cos(angle) * ptrEnd, 2.0f);
    }

    juce::Label* createSliderTextBox(juce::Slider& slider) override {
        auto* l = juce::LookAndFeel_V4::createSliderTextBox(slider);
        l->setFont(makeMonoFont(10.5f, true));
        l->setJustificationType(juce::Justification::centred);
        l->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        l->setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour(juce::Label::textColourId, juce::Colour(0xFF4A3321));
        l->setColour(juce::Label::backgroundWhenEditingColourId, juce::Colour(0xFF3B281C));
        l->setColour(juce::Label::textWhenEditingColourId, juce::Colour(0xFFF5C531));
        l->setColour(juce::Label::outlineWhenEditingColourId, juce::Colour(0xFFE6B44C));
        return l;
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& bgCol, bool isHighlighted, bool isDown) override {
        if (!button.getProperties().contains("variant")) {
            juce::LookAndFeel_V4::drawButtonBackground(g, button, bgCol, isHighlighted, isDown);
            return;
        }
        const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        if (bounds.isEmpty() || bounds.getWidth() < 1.0f || bounds.getHeight() < 1.0f) return;
        const auto variant = button.getProperties().getWithDefault("variant", juce::String("sand")).toString();
        const bool active = button.getToggleState();

        if (variant == "transparent") {
            if (isHighlighted) {
                g.setColour(juce::Colour(0x1EFFFFFF));
                g.fillRoundedRectangle(bounds, bounds.getHeight() * 0.5f);
            }
            return;
        }

        const float corner = (variant == "square") ? 7.0f
                           : (variant == "curve")  ? 5.0f
                           : bounds.getHeight() * 0.5f;

        juce::Colour topC(0xA6FFFFFF), botC(0x88F5ECDA), borderC(0xCCFFFFFF), ringC(0x4D5D412C);

        if (variant == "modToggle") {
            if (active) {
                topC = juce::Colour(0xE8FFFFFF); botC = juce::Colour(0xD6FAF3E3);
                borderC = juce::Colour(0xEEFFFFFF); ringC = juce::Colour(0x553C281A);
            } else {
                topC = juce::Colour(0x8C3C281A); botC = juce::Colour(0x8C2D1D12);
                borderC = juce::Colour(0x40FFFFFF); ringC = juce::Colour(0x55180E08);
            }
        } else if (variant == "crt") {
            if (active) {
                topC = juce::Colour(0xE8EEB14D); botC = juce::Colour(0xE8DE9B34);
                borderC = juce::Colour(0xFFF9D78C); ringC = juce::Colour(0x6640240C);
            } else {
                topC = juce::Colour(0xAA1D1008); botC = juce::Colour(0xAA140A04);
                borderC = juce::Colour(0x40FFFFFF); ringC = juce::Colour(0x44000000);
            }
        } else if (variant == "dark") {
            if (active) {
                topC = juce::Colour(0xFFEFC05B); botC = juce::Colour(0xFFE1A93B);
                borderC = juce::Colour(0xAAFFFFFF); ringC = juce::Colour(0x66241710);
            } else {
                topC = juce::Colour(0xCC483223); botC = juce::Colour(0xCC332116);
                borderC = juce::Colour(0x45FFFFFF); ringC = juce::Colour(0x80241710);
            }
        } else if (variant == "teal") {
            if (active) {
                topC = juce::Colour(0xEE6FA9A0); botC = juce::Colour(0xEE568E86);
                borderC = juce::Colour(0x80FFFFFF); ringC = juce::Colour(0x703C281A);
            }
        } else if (variant == "red" || variant == "coral") {
            if (active) {
                topC = juce::Colour(0xEEE58467); botC = juce::Colour(0xEED4684B);
                borderC = juce::Colour(0x80FFFFFF); ringC = juce::Colour(0x703C281A);
            }
        } else if (variant == "amber" || variant == "sand" || variant == "curve") {
            if (active) {
                topC = juce::Colour(0xF0ECC05E); botC = juce::Colour(0xE8DDA23B);
                borderC = juce::Colour(0xA6FFFFFF); ringC = juce::Colour(0x663C281A);
            }
        } else if (variant == "modalGold") {
            topC = juce::Colour(0xFFF2D694); botC = juce::Colour(0xFFE2BE6C);
            borderC = juce::Colour(0x80FFFFFF); ringC = juce::Colour(0x66241710);
        } else if (variant == "modalDark") {
            topC = active ? juce::Colour(0xFF4A617A) : juce::Colour(0xFF24232D);
            botC = active ? juce::Colour(0xFF3A4E64) : juce::Colour(0xFF1A1921);
            borderC = active ? juce::Colour(0xFFF28B18) : juce::Colour(0x38F2D694);
            ringC = juce::Colour(0x66000000);
        } else if (variant == "modalRed") {
            topC = juce::Colour(0xFF5A1D22); botC = juce::Colour(0xFF3A1518);
            borderC = juce::Colour(0x88ED1C24); ringC = juce::Colour(0x66000000);
        } else if (variant == "genreCat") {
            topC = active ? juce::Colour(0xFF234A4B) : juce::Colour(0x0018171E);
            botC = topC;
            borderC = juce::Colours::transparentBlack;
            ringC = juce::Colours::transparentBlack;
        }

        if (isHighlighted && button.isEnabled()) {
            topC = topC.brighter(0.08f);
            botC = botC.brighter(0.06f);
        }
        if (isDown && button.isEnabled()) {
            topC = topC.darker(0.08f);
            botC = botC.darker(0.08f);
        }

        if (topC.getAlpha() > 0) {
            juce::ColourGradient grad(topC, bounds.getTopLeft(), botC, bounds.getBottomLeft(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, corner);
        }
        if (ringC.getAlpha() > 0) {
            g.setColour(ringC);
            g.drawRoundedRectangle(bounds, corner, 1.0f);
        }
        if (borderC.getAlpha() > 0) {
            g.setColour(borderC);
            g.drawRoundedRectangle(bounds.reduced(0.8f), juce::jmax(1.0f, corner - 0.8f), 0.9f);
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool isMouseOver, bool isButtonDown) override {
        if (!button.getProperties().contains("variant")) {
            juce::LookAndFeel_V4::drawButtonText(g, button, isMouseOver, isButtonDown);
            return;
        }
        const auto variant = button.getProperties().getWithDefault("variant", juce::String("sand")).toString();
        const bool active = button.getToggleState();

        juce::Colour txtCol(0xFF2D1D12);
        if (variant == "modToggle") {
            txtCol = active ? juce::Colour(0xFF24150B) : juce::Colour(0xE6FAF3E3);
        } else if (variant == "crt") {
            txtCol = active ? juce::Colour(0xFF241308) : juce::Colour(0xE6E5B363);
        } else if (variant == "dark") {
            txtCol = active ? juce::Colour(0xFF24150B) : juce::Colour(0xFFEAE0C6);
        } else if (variant == "teal" || variant == "red" || variant == "coral") {
            txtCol = active ? juce::Colour(0xFFFAF3E3) : juce::Colour(0xFF2D1D12);
        } else if (variant == "amber" || variant == "sand" || variant == "curve" || variant == "modalGold") {
            txtCol = juce::Colour(0xFF24150B);
        } else if (variant == "modalDark") {
            txtCol = active ? juce::Colour(0xFFF2D694) : juce::Colour(0xCCF2EAD3);
        } else if (variant == "modalRed") {
            txtCol = juce::Colour(0xFFFF6E6E);
        } else if (variant == "genreCat") {
            txtCol = active ? juce::Colour(0xFFF2D694) : juce::Colour(0xBFF2EAD3);
        } else if (variant == "transparent") {
            txtCol = juce::Colour(0xFFEAE0C6);
        }

        if (!button.isEnabled()) txtCol = txtCol.withAlpha(0.45f);
        g.setColour(txtCol);
        const float fontH = juce::jlimit(8.5f, 13.0f, static_cast<float>(button.getHeight()) * 0.48f);
        g.setFont(makeDisplayFont(fontH, true));
        const auto justify = (variant == "genreCat") ? juce::Justification::centredLeft : juce::Justification::centred;
        auto txtArea = button.getLocalBounds().reduced(variant == "genreCat" ? 8 : 4, 1);
        g.drawFittedText(button.getButtonText(), txtArea, justify, 1, 0.85f);
    }
};

} // namespace ashkar::ui
