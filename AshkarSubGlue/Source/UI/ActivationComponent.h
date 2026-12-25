#pragma once
#include <JuceHeader.h>
#include <functional>
#include "../License/HardwareId.h"
#include "../License/LicenseConfig.h"
#include "../License/LicenseManager.h"

namespace ashkar::ui {

class ActivationComponent : public juce::Component {
public:
    ActivationComponent(ashkar::license::LicenseManager& lm, std::function<void()> onUnlocked)
        : licenseManager(lm), onActivatedCallback(std::move(onUnlocked)) {
        addAndMakeVisible(emailEditor);
        emailEditor.setTextToShowWhenEmpty("Purchase Email Address (e.g. producer@domain.com)", juce::Colour(0xFF8C725B));
        emailEditor.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xFF281910));
        emailEditor.setColour(juce::TextEditor::textColourId, juce::Colour(0xFFFAF3E3));
        emailEditor.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xFF6B4C34));

        addAndMakeVisible(keyEditor);
        keyEditor.setTextToShowWhenEmpty("ASG-XXXX-XXXX-XXXX-XXXX-XXXX-XXXX", juce::Colour(0xFF8C725B));
        keyEditor.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xFF281910));
        keyEditor.setColour(juce::TextEditor::textColourId, juce::Colour(0xFFF5C531));
        keyEditor.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xFF6B4C34));

        addAndMakeVisible(pasteBtn);
        pasteBtn.setButtonText("PASTE KEY");
        pasteBtn.onClick = [this] {
            const auto clip = juce::SystemClipboard::getTextFromClipboard().trim();
            if (clip.isNotEmpty()) keyEditor.setText(clip.toUpperCase());
        };

        addAndMakeVisible(activateBtn);
        activateBtn.setButtonText("ACTIVATE LICENSE");
        activateBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFE6B44C));
        activateBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFF24150B));
        activateBtn.onClick = [this] { handleActivate(); };

        addAndMakeVisible(copyDeviceBtn);
        copyDeviceBtn.setButtonText("COPY DEVICE ID");
        copyDeviceBtn.onClick = [this] {
            juce::SystemClipboard::copyTextToClipboard(ashkar::license::HardwareId::getFingerprint());
            statusLabel.setText("Device ID copied to clipboard for support.", juce::dontSendNotification);
        };

        addAndMakeVisible(purchaseLink);
        purchaseLink.setButtonText("Purchase License");
        purchaseLink.setURL(juce::URL(ASHKAR_PURCHASE_URL));
        purchaseLink.setColour(juce::HyperlinkButton::textColourId, juce::Colour(0xFF3E6E68));

        addAndMakeVisible(supportLink);
        supportLink.setButtonText("Contact Support");
        supportLink.setURL(juce::URL(ASHKAR_SUPPORT_URL));
        supportLink.setColour(juce::HyperlinkButton::textColourId, juce::Colour(0xFFB2553B));

        addAndMakeVisible(statusLabel);
        statusLabel.setJustificationType(juce::Justification::centred);
        statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xFF3A2618));
        statusLabel.setText("Enter your purchase email and license key to authorize this computer.", juce::dontSendNotification);
    }

    void paint(juce::Graphics& g) override {
        // Warm vintage cream background matching ASHKAR SUB-GLUE
        g.fillAll(juce::Colour(0xFFF3E6CA));
        if (getWidth() < 200 || getHeight() < 200) return;

        // Top coral header bar
        g.setColour(juce::Colour(0xFFCF6352));
        g.fillRect(0, 0, getWidth(), 54);

        g.setColour(juce::Colour(0xFF5B8A82));
        g.fillRoundedRectangle(20.0f, 11.0f, 210.0f, 32.0f, 16.0f);
        g.setColour(juce::Colour(0xFFFAF3E3));
        g.setFont(juce::Font(juce::FontOptions(16.0f, juce::Font::bold)));
        g.drawText(ASHKAR_PRODUCT_NAME, 28, 11, 194, 32, juce::Justification::centred);

        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::plain)));
        g.drawText("v" ASHKAR_PRODUCT_VERSION "  |  COMMERCIAL ACTIVATION", 246, 11, juce::jmax(40, getWidth() - 260), 32, juce::Justification::centredLeft);

        // Central CRT-inspired card
        const auto card = getLocalBounds().reduced(70, 80);
        if (card.isEmpty()) return;
        g.setColour(juce::Colour(0xFFFAF1DC));
        g.fillRoundedRectangle(card.toFloat(), 16.0f);
        g.setColour(juce::Colour(0xFF5D412C));
        g.drawRoundedRectangle(card.toFloat(), 16.0f, 1.5f);

        // Privacy notice & Device ID footer
        g.setColour(juce::Colour(0xFF5E4431));
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::plain)));
        g.drawText("Device ID: " + ashkar::license::HardwareId::getShortDisplayId() +
                       "   |   Privacy: Only hashed hardware identifiers & activation status are verified. Works offline after activation.",
                   card.getX() + 18, card.getBottom() - 34, juce::jmax(20, card.getWidth() - 36), 24, juce::Justification::centred);
    }

    void resized() override {
        if (getWidth() < 240 || getHeight() < 260) return;
        auto card = getLocalBounds().reduced(96, 106);
        emailEditor.setBounds(card.removeFromTop(36));
        card.removeFromTop(14);
        auto keyRow = card.removeFromTop(36);
        pasteBtn.setBounds(keyRow.removeFromRight(108));
        keyRow.removeFromRight(8);
        keyEditor.setBounds(keyRow);

        card.removeFromTop(18);
        activateBtn.setBounds(card.removeFromTop(42));
        card.removeFromTop(12);
        statusLabel.setBounds(card.removeFromTop(34));

        card.removeFromTop(12);
        auto bottomRow = card.removeFromTop(28);
        copyDeviceBtn.setBounds(bottomRow.removeFromLeft(140));
        purchaseLink.setBounds(bottomRow.removeFromLeft(150));
        supportLink.setBounds(bottomRow.removeFromLeft(140));
    }

private:
    void handleActivate() {
        activateBtn.setEnabled(false);
        statusLabel.setText("Contacting ASHKAR LICENSE CENTER...", juce::dontSendNotification);
        juce::Component::SafePointer<ActivationComponent> safeSelf(this);
        licenseManager.activateAsync(emailEditor.getText(), keyEditor.getText(), [safeSelf](bool ok, juce::String msg) {
            if (!safeSelf) return;
            safeSelf->activateBtn.setEnabled(true);
            safeSelf->statusLabel.setColour(juce::Label::textColourId,
                                            ok ? juce::Colour(0xFF2F6A64) : juce::Colour(0xFFB23B28));
            safeSelf->statusLabel.setText(msg, juce::dontSendNotification);
            if (ok && safeSelf->onActivatedCallback) safeSelf->onActivatedCallback();
        });
    }

    ashkar::license::LicenseManager& licenseManager;
    std::function<void()> onActivatedCallback;
    juce::TextEditor emailEditor, keyEditor;
    juce::TextButton pasteBtn, activateBtn, copyDeviceBtn;
    juce::HyperlinkButton purchaseLink, supportLink;
    juce::Label statusLabel;
};

} // namespace ashkar::ui
